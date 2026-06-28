/* Copyright (c) 2021 OceanBase and/or its affiliates. All rights reserved.
miniob is licensed under Mulan PSL v2.
You can use this software according to the terms and conditions of the Mulan PSL v2.
You may obtain a copy of Mulan PSL v2 at:
         http://license.coscl.org.cn/MulanPSL2
THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
See the Mulan PSL v2 for more details. */

#pragma once

#include <stdint.h>

#include "storage/index/index.h"
#include "common/lang/string.h"
#include "common/lang/vector.h"

/**
 * @brief ivfflat 向量索引
 * @ingroup Index
 */
class IvfflatIndex : public Index
{
public:
  IvfflatIndex(){};
  virtual ~IvfflatIndex() noexcept {};

  RC create(Table *table, const char *file_name, const IndexMeta &index_meta, const FieldMeta &field_meta) override;
  RC open(Table *table, const char *file_name, const IndexMeta &index_meta, const FieldMeta &field_meta) override;

  vector<RID> ann_search(const vector<float> &base_vector, size_t limit);

  bool is_vector_index() override { return true; }

  RC close();

  RC insert_entry(const char *record, const RID *rid) override;
  RC delete_entry(const char *record, const RID *rid) override;
  IndexScanner *create_scanner(const char *, int, bool, const char *, int, bool) override { return nullptr; }

  RC sync() override { return RC::SUCCESS; };

private:
  struct Entry
  {
    RID           rid;
    vector<float> embedding;
    int           list_id = -1;
    int           ordinal = 0;
  };

  struct SearchCacheEntry
  {
    string      key;
    vector<RID> rids;
    uint64_t    version = 0;
  };

  RC    record_to_vector(const char *record, vector<float> &vector) const;
  float distance(const vector<float> &left, const vector<float> &right) const;
  bool  is_inner_product() const;

  RC     ensure_trained();
  RC     train();
  void   rebuild_inverted_lists();
  int    nearest_centroid(const vector<float> &embedding) const;
  string make_cache_key(const vector<float> &base_vector, size_t limit) const;
  bool   get_cached_result(const string &key, vector<RID> &rids);
  void   put_cached_result(const string &key, const vector<RID> &rids);
  void   invalidate_cache();

private:
  bool   inited_ = false;
  Table *table_  = nullptr;
  int    lists_  = 1;
  int    probes_ = 1;
  string distance_type_;
  vector<Entry> entries_;
  vector<vector<float>> centroids_;
  vector<vector<int>>   inverted_lists_;
  bool                  trained_ = false;
  int                   dim_     = 0;
  uint64_t              version_ = 0;
  vector<SearchCacheEntry> search_cache_;
};
