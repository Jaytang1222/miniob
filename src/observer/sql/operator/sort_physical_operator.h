/* Copyright (c) 2021 OceanBase and/or its affiliates. All rights reserved.
miniob is licensed under Mulan PSL v2.
You can use this software according to the terms and conditions of Mulan PSL v2.
You may obtain a copy of Mulan PSL v2 at:
         http://license.coscl.org.cn/MulanPSL2
THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
See the Mulan PSL v2 for more details. */

#pragma once

#include "common/lang/vector.h"
#include "common/value.h"
#include "sql/operator/physical_operator.h"
#include "sql/expr/expression.h"

class SortPhysicalOperator : public PhysicalOperator
{
public:
  explicit SortPhysicalOperator(vector<unique_ptr<Expression>> &&order_by_expressions, int limit = -1)
      : order_by_expressions_(std::move(order_by_expressions)), limit_(limit)
  {}

  virtual ~SortPhysicalOperator() = default;

  PhysicalOperatorType type() const override { return PhysicalOperatorType::SORT; }

  RC     open(Trx *trx) override;
  RC     next() override;
  RC     close() override;
  Tuple *current_tuple() override;
  RC     tuple_schema(TupleSchema &schema) const override;

private:
  struct SortRow
  {
    ValueListTuple tuple;
    vector<Value>  keys;
    int            ordinal = 0;
  };

private:
  vector<unique_ptr<Expression>> order_by_expressions_;
  vector<SortRow>                rows_;
  int                            next_pos_    = 0;
  int                            current_pos_ = -1;
  int                            limit_       = -1;
};
