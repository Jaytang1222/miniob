/* Copyright (c) 2021 OceanBase and/or its affiliates. All rights reserved.
miniob is licensed under Mulan PSL v2.
You can use this software according to the terms and conditions of the Mulan PSL v2.
You may obtain a copy of Mulan PSL v2 at:
         http://license.coscl.org.cn/MulanPSL2
THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
See the Mulan PSL v2 for more details. */

#include "sql/operator/vector_index_scan_physical_operator.h"

#include "common/log/log.h"
#include "storage/index/ivfflat_index.h"
#include "storage/table/table.h"

using namespace std;

VectorIndexScanPhysicalOperator::VectorIndexScanPhysicalOperator(
    Table *table, IvfflatIndex *index, vector<float> query_vector, int limit)
    : table_(table), index_(index), query_vector_(std::move(query_vector)), limit_(limit)
{}

RC VectorIndexScanPhysicalOperator::open(Trx *)
{
  if (table_ == nullptr || index_ == nullptr) {
    return RC::INVALID_ARGUMENT;
  }

  const size_t search_limit = limit_ >= 0 ? static_cast<size_t>(limit_) : 0;
  rids_ = index_->ann_search(query_vector_, search_limit);
  next_pos_ = 0;
  tuple_.set_schema(table_, table_->table_meta().field_metas());
  return RC::SUCCESS;
}

RC VectorIndexScanPhysicalOperator::next()
{
  if (next_pos_ >= static_cast<int>(rids_.size())) {
    return RC::RECORD_EOF;
  }

  RC rc = table_->get_record(rids_[next_pos_++], current_record_);
  if (rc != RC::SUCCESS) {
    LOG_WARN("failed to get record by rid from vector index. rc=%s", strrc(rc));
    return rc;
  }
  tuple_.set_record(&current_record_);
  return RC::SUCCESS;
}

RC VectorIndexScanPhysicalOperator::close()
{
  rids_.clear();
  next_pos_ = 0;
  return RC::SUCCESS;
}

Tuple *VectorIndexScanPhysicalOperator::current_tuple()
{
  tuple_.set_record(&current_record_);
  return &tuple_;
}

RC VectorIndexScanPhysicalOperator::tuple_schema(TupleSchema &schema) const
{
  if (table_ == nullptr) {
    return RC::INVALID_ARGUMENT;
  }

  const vector<FieldMeta> *field_metas = table_->table_meta().field_metas();
  for (const FieldMeta &field_meta : *field_metas) {
    schema.append_cell(table_->name(), field_meta.name());
  }
  return RC::SUCCESS;
}

string VectorIndexScanPhysicalOperator::param() const
{
  if (table_ == nullptr || index_ == nullptr) {
    return "";
  }
  return string(table_->name()) + "." + index_->index_meta().field();
}
