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

#include "sql/operator/logical_operator.h"

class SortLogicalOperator : public LogicalOperator
{
public:
  explicit SortLogicalOperator(vector<unique_ptr<Expression>> &&order_by_expressions, int limit = -1)
      : limit_(limit)
  {
    expressions_ = std::move(order_by_expressions);
  }

  virtual ~SortLogicalOperator() = default;

  LogicalOperatorType type() const override { return LogicalOperatorType::SORT; }
  OpType              get_op_type() const override { return OpType::ORDERBY; }

  vector<unique_ptr<Expression>> &order_by_expressions() { return expressions_; }
  int                             limit() const { return limit_; }

private:
  int limit_ = -1;
};
