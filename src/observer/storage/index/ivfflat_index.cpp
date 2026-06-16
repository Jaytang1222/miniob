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
  RC rc = record_to_vector(record, entry.embedding);
  if (rc != RC::SUCCESS) {
    return rc;
  }

  entries_.emplace_back(std::move(entry));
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
  return RC::SUCCESS;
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

  if (0 == strcasecmp(distance_type_.c_str(), "INNER_PRODUCT") ||
      0 == strcasecmp(distance_type_.c_str(), "DOT")) {
    return static_cast<float>(dot);
  }

  return static_cast<float>(sqrt(squared_l2));
}

vector<RID> IvfflatIndex::ann_search(const vector<float> &base_vector, size_t limit)
{
  if (limit == 0) {
    return vector<RID>();
  }

  struct Candidate
  {
    RID   rid;
    float distance;
    int   ordinal;
  };

  vector<Candidate> candidates;
  candidates.reserve(entries_.size());
  int ordinal = 0;
  for (const Entry &entry : entries_) {
    if (entry.embedding.size() != base_vector.size()) {
      continue;
    }
    candidates.push_back(Candidate{entry.rid, distance(entry.embedding, base_vector), ordinal++});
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
  return rids;
}
