/* Copyright (c) 2021 OceanBase and/or its affiliates. All rights reserved.
miniob is licensed under Mulan PSL v2.
You can use this software according to the terms and conditions of Mulan PSL v2.
You may obtain a copy of Mulan PSL v2 at:
         http://license.coscl.org.cn/MulanPSL2
THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
See the Mulan PSL v2 for more details. */

#include "sql/operator/sort_physical_operator.h"

#include <algorithm>
#include <stdint.h>

#include "common/log/log.h"
#include "storage/trx/trx.h"

using namespace std;

RC SortPhysicalOperator::open(Trx *trx)
{
  if (children_.size() != 1) {
    LOG_WARN("sort operator should have exactly one child");
    return RC::INTERNAL;
  }

  rows_.clear();
  next_pos_    = 0;
  current_pos_ = -1;

  PhysicalOperator &child = *children_[0];
  RC rc = child.open(trx);
  if (OB_FAIL(rc)) {
    LOG_WARN("failed to open child operator. rc=%s", strrc(rc));
    return rc;
  }

  int ordinal = 0;
  while (RC::SUCCESS == (rc = child.next())) {
    Tuple *tuple = child.current_tuple();
    if (tuple == nullptr) {
      LOG_WARN("child tuple is null");
      return RC::INTERNAL;
    }

    SortRow row;
    rc = ValueListTuple::make(*tuple, row.tuple);
    if (OB_FAIL(rc)) {
      LOG_WARN("failed to materialize tuple for sort. rc=%s", strrc(rc));
      return rc;
    }

    row.keys.reserve(order_by_expressions_.size());
    for (const unique_ptr<Expression> &expr : order_by_expressions_) {
      Value key;
      rc = expr->get_value(*tuple, key);
      if (OB_FAIL(rc)) {
        LOG_WARN("failed to get order by value. rc=%s", strrc(rc));
        return rc;
      }
      row.keys.emplace_back(std::move(key));
    }
    row.ordinal = ordinal++;
    rows_.emplace_back(std::move(row));
  }

  if (rc != RC::RECORD_EOF) {
    LOG_WARN("failed to read child operator for sort. rc=%s", strrc(rc));
    return rc;
  }

  stable_sort(rows_.begin(), rows_.end(), [](const SortRow &left, const SortRow &right) {
    const size_t key_num = min(left.keys.size(), right.keys.size());
    for (size_t i = 0; i < key_num; i++) {
      const int cmp = left.keys[i].compare(right.keys[i]);
      if (cmp == INT32_MAX) {
        return false;
      }
      if (cmp != 0) {
        return cmp < 0;
      }
    }
    return left.ordinal < right.ordinal;
  });

  if (limit_ >= 0 && static_cast<int>(rows_.size()) > limit_) {
    rows_.resize(limit_);
  }

  return RC::SUCCESS;
}

RC SortPhysicalOperator::next()
{
  if (next_pos_ >= static_cast<int>(rows_.size())) {
    current_pos_ = -1;
    return RC::RECORD_EOF;
  }

  current_pos_ = next_pos_++;
  return RC::SUCCESS;
}

RC SortPhysicalOperator::close()
{
  rows_.clear();
  next_pos_    = 0;
  current_pos_ = -1;

  if (!children_.empty()) {
    return children_[0]->close();
  }
  return RC::SUCCESS;
}

Tuple *SortPhysicalOperator::current_tuple()
{
  if (current_pos_ < 0 || current_pos_ >= static_cast<int>(rows_.size())) {
    return nullptr;
  }
  return &rows_[current_pos_].tuple;
}

RC SortPhysicalOperator::tuple_schema(TupleSchema &schema) const
{
  if (children_.empty()) {
    return RC::INTERNAL;
  }
  return children_[0]->tuple_schema(schema);
}
