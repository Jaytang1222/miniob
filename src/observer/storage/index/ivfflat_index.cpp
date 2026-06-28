/* Copyright (c) 2021 OceanBase and/or its affiliates. All rights reserved.
miniob is licensed under Mulan PSL v2.
You can use this software according to the terms and conditions of the Mulan PSL v2.
You may obtain a copy of Mulan PSL v2 at:
         http://license.coscl.org.cn/MulanPSL2
THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
See the Mulan PSL v2 for more details. */

#include "storage/index/ivfflat_index.h"

#include <algorithm>
#include <limits>
#include <math.h>
#include <stdint.h>
#include <string.h>

#include "common/log/log.h"
#include "storage/record/record_scanner.h"
#include "storage/table/table.h"

using namespace std;

RC IvfflatIndex::create(Table *table, const char *, const IndexMeta &index_meta, const FieldMeta &field_meta)
{
  RC rc = init(index_meta, field_meta);
  if (rc != RC::SUCCESS) {
    return rc;
  }

  table_ = table;
  lists_ = max(1, index_meta.lists());
  probes_ = max(1, index_meta.probes());
  distance_type_ = index_meta.distance();
  entries_.clear();
  centroids_.clear();
  inverted_lists_.clear();
  search_cache_.clear();
  trained_ = false;
  dim_ = 0;
  version_++;
  inited_ = true;
  return RC::SUCCESS;
}

RC IvfflatIndex::open(Table *table, const char *file_name, const IndexMeta &index_meta, const FieldMeta &field_meta)
{
  RC rc = create(table, file_name, index_meta, field_meta);
  if (rc != RC::SUCCESS) {
    return rc;
  }

  RecordScanner *scanner = nullptr;
  rc = table_->get_record_scanner(scanner, nullptr, ReadWriteMode::READ_ONLY);
  if (rc != RC::SUCCESS) {
    LOG_WARN("failed to open scanner while rebuilding ivfflat index. rc=%s", strrc(rc));
    return rc;
  }

  Record record;
  while (RC::SUCCESS == (rc = scanner->next(record))) {
    rc = insert_entry(record.data(), &record.rid());
    if (rc != RC::SUCCESS) {
      scanner->close_scan();
      delete scanner;
      return rc;
    }
  }

  RC close_rc = scanner->close_scan();
  delete scanner;
  if (rc == RC::RECORD_EOF) {
    rc = close_rc;
  }
  return rc;
}

RC IvfflatIndex::close()
{
  entries_.clear();
  centroids_.clear();
  inverted_lists_.clear();
  search_cache_.clear();
  trained_ = false;
  dim_ = 0;
  inited_ = false;
  return RC::SUCCESS;
}

RC IvfflatIndex::record_to_vector(const char *record, vector<float> &vector) const
{
  if (record == nullptr) {
    return RC::INVALID_ARGUMENT;
  }

  const int len = field_meta_.len();
  if (len <= 0 || len % static_cast<int>(sizeof(float)) != 0) {
    return RC::INVALID_ARGUMENT;
  }

  const int dim = len / static_cast<int>(sizeof(float));
  const float *data = reinterpret_cast<const float *>(record + field_meta_.offset());
  vector.assign(data, data + dim);
  return RC::SUCCESS;
}

RC IvfflatIndex::insert_entry(const char *record, const RID *rid)
{
  if (!inited_ || rid == nullptr) {
    return RC::INVALID_ARGUMENT;
  }

  Entry entry;
  entry.rid = *rid;
  entry.ordinal = static_cast<int>(entries_.size());
  RC rc = record_to_vector(record, entry.embedding);
  if (rc != RC::SUCCESS) {
    return rc;
  }
  if (dim_ == 0) {
    dim_ = static_cast<int>(entry.embedding.size());
  } else if (entry.embedding.size() != static_cast<size_t>(dim_)) {
    return RC::INVALID_ARGUMENT;
  }

  if (trained_ && !centroids_.empty()) {
    entry.list_id = nearest_centroid(entry.embedding);
    if (entry.list_id >= 0 && entry.list_id < static_cast<int>(inverted_lists_.size())) {
      inverted_lists_[entry.list_id].push_back(static_cast<int>(entries_.size()));
    }
  }
  entries_.emplace_back(std::move(entry));
  invalidate_cache();
  return RC::SUCCESS;
}

RC IvfflatIndex::delete_entry(const char *, const RID *rid)
{
  if (rid == nullptr) {
    return RC::INVALID_ARGUMENT;
  }

  auto it = remove_if(entries_.begin(), entries_.end(), [rid](const Entry &entry) { return entry.rid == *rid; });
  if (it == entries_.end()) {
    return RC::RECORD_INVALID_KEY;
  }
  entries_.erase(it, entries_.end());
  for (int i = 0; i < static_cast<int>(entries_.size()); i++) {
    entries_[i].ordinal = i;
  }
  if (trained_) {
    rebuild_inverted_lists();
  }
  invalidate_cache();
  return RC::SUCCESS;
}

bool IvfflatIndex::is_inner_product() const
{
  return 0 == strcasecmp(distance_type_.c_str(), "INNER_PRODUCT") ||
         0 == strcasecmp(distance_type_.c_str(), "DOT");
}

float IvfflatIndex::distance(const vector<float> &left, const vector<float> &right) const
{
  double dot = 0.0;
  double left_norm = 0.0;
  double right_norm = 0.0;
  double squared_l2 = 0.0;

  const size_t dim = min(left.size(), right.size());
  for (size_t i = 0; i < dim; i++) {
    const double l = left[i];
    const double r = right[i];
    dot += l * r;
    left_norm += l * l;
    right_norm += r * r;
    const double diff = l - r;
    squared_l2 += diff * diff;
  }

  if (0 == strcasecmp(distance_type_.c_str(), "COSINE") ||
      0 == strcasecmp(distance_type_.c_str(), "COSINE_DISTANCE")) {
    if (left_norm <= 0.0 || right_norm <= 0.0) {
      return numeric_limits<float>::max();
    }
    return static_cast<float>(1.0 - dot / (sqrt(left_norm) * sqrt(right_norm)));
  }

  if (is_inner_product()) {
    return static_cast<float>(-dot);
  }

  return static_cast<float>(sqrt(squared_l2));
}

int IvfflatIndex::nearest_centroid(const vector<float> &embedding) const
{
  if (centroids_.empty()) {
    return -1;
  }

  int   nearest = 0;
  float best    = distance(embedding, centroids_.front());
  for (int i = 1; i < static_cast<int>(centroids_.size()); i++) {
    const float current = distance(embedding, centroids_[i]);
    if (current < best) {
      nearest = i;
      best = current;
    }
  }
  return nearest;
}

RC IvfflatIndex::ensure_trained()
{
  if (trained_) {
    return RC::SUCCESS;
  }
  return train();
}

RC IvfflatIndex::train()
{
  centroids_.clear();
  inverted_lists_.clear();
  search_cache_.clear();

  if (entries_.empty()) {
    trained_ = true;
    return RC::SUCCESS;
  }

  dim_ = static_cast<int>(entries_.front().embedding.size());
  if (dim_ <= 0) {
    return RC::INVALID_ARGUMENT;
  }
  for (const Entry &entry : entries_) {
    if (entry.embedding.size() != static_cast<size_t>(dim_)) {
      return RC::INVALID_ARGUMENT;
    }
  }

  const int centroid_count = max(1, min(lists_, static_cast<int>(entries_.size())));
  centroids_.resize(centroid_count);
  for (int i = 0; i < centroid_count; i++) {
    const int entry_index =
        static_cast<int>((static_cast<int64_t>(i) * static_cast<int64_t>(entries_.size())) / centroid_count);
    centroids_[i] = entries_[entry_index].embedding;
  }

  vector<int> assignments(entries_.size(), 0);
  const int max_iterations = 8;
  for (int iter = 0; iter < max_iterations; iter++) {
    bool changed = false;
    for (int i = 0; i < static_cast<int>(entries_.size()); i++) {
      const int list_id = nearest_centroid(entries_[i].embedding);
      if (list_id >= 0 && assignments[i] != list_id) {
        assignments[i] = list_id;
        changed = true;
      }
    }

    vector<vector<float>> sums(centroid_count, vector<float>(dim_, 0.0f));
    vector<int> counts(centroid_count, 0);
    for (int i = 0; i < static_cast<int>(entries_.size()); i++) {
      const int list_id = assignments[i];
      counts[list_id]++;
      for (int d = 0; d < dim_; d++) {
        sums[list_id][d] += entries_[i].embedding[d];
      }
    }

    for (int i = 0; i < centroid_count; i++) {
      if (counts[i] == 0) {
        continue;
      }
      for (int d = 0; d < dim_; d++) {
        sums[i][d] /= counts[i];
      }
      centroids_[i] = std::move(sums[i]);
    }

    if (!changed) {
      break;
    }
  }

  trained_ = true;
  rebuild_inverted_lists();
  return RC::SUCCESS;
}

void IvfflatIndex::rebuild_inverted_lists()
{
  inverted_lists_.clear();
  inverted_lists_.resize(centroids_.size());
  if (centroids_.empty()) {
    return;
  }

  for (int i = 0; i < static_cast<int>(entries_.size()); i++) {
    entries_[i].list_id = nearest_centroid(entries_[i].embedding);
    if (entries_[i].list_id >= 0) {
      inverted_lists_[entries_[i].list_id].push_back(i);
    }
  }
}

string IvfflatIndex::make_cache_key(const vector<float> &base_vector, size_t limit) const
{
  string key;
  key.reserve(sizeof(float) * base_vector.size() + distance_type_.size() + 64);
  key.append(reinterpret_cast<const char *>(&version_), sizeof(version_));
  key.append(reinterpret_cast<const char *>(&limit), sizeof(limit));
  key.append(reinterpret_cast<const char *>(&probes_), sizeof(probes_));
  key.append(distance_type_);
  key.push_back('\0');
  if (!base_vector.empty()) {
    key.append(reinterpret_cast<const char *>(base_vector.data()), sizeof(float) * base_vector.size());
  }
  return key;
}

bool IvfflatIndex::get_cached_result(const string &key, vector<RID> &rids)
{
  for (auto it = search_cache_.begin(); it != search_cache_.end(); ++it) {
    if (it->version == version_ && it->key == key) {
      rids = it->rids;
      SearchCacheEntry cache_entry = std::move(*it);
      search_cache_.erase(it);
      search_cache_.emplace_back(std::move(cache_entry));
      return true;
    }
  }
  return false;
}

void IvfflatIndex::put_cached_result(const string &key, const vector<RID> &rids)
{
  const size_t max_cache_size = 16;
  if (search_cache_.size() >= max_cache_size) {
    search_cache_.erase(search_cache_.begin());
  }
  search_cache_.push_back(SearchCacheEntry{key, rids, version_});
}

void IvfflatIndex::invalidate_cache()
{
  version_++;
  search_cache_.clear();
}

vector<RID> IvfflatIndex::ann_search(const vector<float> &base_vector, size_t limit)
{
  if (limit == 0) {
    return vector<RID>();
  }
  if (base_vector.empty() || ensure_trained() != RC::SUCCESS || centroids_.empty()) {
    return vector<RID>();
  }
  if (base_vector.size() != static_cast<size_t>(dim_)) {
    return vector<RID>();
  }

  const string cache_key = make_cache_key(base_vector, limit);
  vector<RID> cached_rids;
  if (get_cached_result(cache_key, cached_rids)) {
    return cached_rids;
  }

  struct Candidate
  {
    RID   rid;
    float distance;
    int   ordinal;
  };

  struct Probe
  {
    int   list_id;
    float distance;
  };

  vector<Probe> probes;
  probes.reserve(centroids_.size());
  for (int i = 0; i < static_cast<int>(centroids_.size()); i++) {
    probes.push_back(Probe{i, distance(base_vector, centroids_[i])});
  }
  stable_sort(probes.begin(), probes.end(), [](const Probe &left, const Probe &right) {
    if (left.distance != right.distance) {
      return left.distance < right.distance;
    }
    return left.list_id < right.list_id;
  });

  const int probe_count = max(1, min(probes_, static_cast<int>(probes.size())));
  vector<Candidate> candidates;
  for (int i = 0; i < probe_count; i++) {
    const int list_id = probes[i].list_id;
    if (list_id < 0 || list_id >= static_cast<int>(inverted_lists_.size())) {
      continue;
    }
    for (const int entry_index : inverted_lists_[list_id]) {
      if (entry_index < 0 || entry_index >= static_cast<int>(entries_.size())) {
        continue;
      }
      const Entry &entry = entries_[entry_index];
      if (entry.embedding.size() != base_vector.size()) {
        continue;
      }
      candidates.push_back(Candidate{entry.rid, distance(entry.embedding, base_vector), entry.ordinal});
    }
  }

  stable_sort(candidates.begin(), candidates.end(), [](const Candidate &left, const Candidate &right) {
    if (left.distance != right.distance) {
      return left.distance < right.distance;
    }
    return left.ordinal < right.ordinal;
  });

  if (limit > 0 && candidates.size() > limit) {
    candidates.resize(limit);
  }

  vector<RID> rids;
  rids.reserve(candidates.size());
  for (const Candidate &candidate : candidates) {
    rids.emplace_back(candidate.rid);
  }
  put_cached_result(cache_key, rids);
  return rids;
}
