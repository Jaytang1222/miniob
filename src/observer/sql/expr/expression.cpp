/* Copyright (c) 2021 OceanBase and/or its affiliates. All rights reserved.
miniob is licensed under Mulan PSL v2.
You can use this software according to the terms and conditions of the Mulan PSL v2.
You may obtain a copy of Mulan PSL v2 at:
         http://license.coscl.org.cn/MulanPSL2
THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
See the Mulan PSL v2 for more details. */

//
// Created by Wangyunlai on 2022/07/05.
//

#include "sql/expr/expression.h"
#include "sql/expr/tuple.h"
#include "sql/expr/arithmetic_operator.hpp"
#include "common/lang/limits.h"
#include <algorithm>
#include <math.h>

using namespace std;

RC FieldExpr::get_value(const Tuple &tuple, Value &value) const
{
  return tuple.find_cell(TupleCellSpec(table_name(), field_name()), value);
}

bool FieldExpr::equal(const Expression &other) const
{
  if (this == &other) {
    return true;
  }
  if (other.type() != ExprType::FIELD) {
    return false;
  }
  const auto &other_field_expr = static_cast<const FieldExpr &>(other);
  return table_name() == other_field_expr.table_name() && field_name() == other_field_expr.field_name();
}

// TODO: 在进行表达式计算时，`chunk` 包含了所有列，因此可以通过 `field_id` 获取到对应列。
// 后续可以优化成在 `FieldExpr` 中存储 `chunk` 中某列的位置信息。
RC FieldExpr::get_column(Chunk &chunk, Column &column)
{
  if (pos_ != -1) {
    column.reference(chunk.column(pos_));
  } else {
    column.reference(chunk.column(field().meta()->field_id()));
  }
  return RC::SUCCESS;
}

bool ValueExpr::equal(const Expression &other) const
{
  if (this == &other) {
    return true;
  }
  if (other.type() != ExprType::VALUE) {
    return false;
  }
  const auto &other_value_expr = static_cast<const ValueExpr &>(other);
  return value_.compare(other_value_expr.get_value()) == 0;
}

RC ValueExpr::get_value(const Tuple &tuple, Value &value) const
{
  value = value_;
  return RC::SUCCESS;
}

RC ValueExpr::get_column(Chunk &chunk, Column &column)
{
  column.init(value_, chunk.rows());
  return RC::SUCCESS;
}

/////////////////////////////////////////////////////////////////////////////////
CastExpr::CastExpr(unique_ptr<Expression> child, AttrType cast_type) : child_(std::move(child)), cast_type_(cast_type)
{}

CastExpr::~CastExpr() {}

RC CastExpr::cast(const Value &value, Value &cast_value) const
{
  RC rc = RC::SUCCESS;
  if (this->value_type() == value.attr_type()) {
    cast_value = value;
    return rc;
  }
  rc = Value::cast_to(value, cast_type_, cast_value);
  return rc;
}

RC CastExpr::get_value(const Tuple &tuple, Value &result) const
{
  Value value;
  RC rc = child_->get_value(tuple, value);
  if (rc != RC::SUCCESS) {
    return rc;
  }

  return cast(value, result);
}

RC CastExpr::get_column(Chunk &chunk, Column &column)
{
  Column child_column;
  RC rc = child_->get_column(chunk, child_column);
  if (rc != RC::SUCCESS) {
    return rc;
  }
  column.init(cast_type_, child_column.attr_len());
  for (int i = 0; i < child_column.count(); ++i) {
    Value value = child_column.get_value(i);
    Value cast_value;
    rc = cast(value, cast_value);
    if (rc != RC::SUCCESS) {
      return rc;
    }
    column.append_value(cast_value);
  }
  return rc;
}

RC CastExpr::try_get_value(Value &result) const
{
  Value value;
  RC rc = child_->try_get_value(value);
  if (rc != RC::SUCCESS) {
    return rc;
  }

  return cast(value, result);
}

////////////////////////////////////////////////////////////////////////////////

ComparisonExpr::ComparisonExpr(CompOp comp, unique_ptr<Expression> left, unique_ptr<Expression> right)
    : comp_(comp), left_(std::move(left)), right_(std::move(right))
{
}

ComparisonExpr::~ComparisonExpr() {}

RC ComparisonExpr::compare_value(const Value &left, const Value &right, bool &result) const
{
  RC  rc         = RC::SUCCESS;

  // VECTOR类型只能做等值比较,不能与其他类型比较
  if (left.attr_type() == AttrType::VECTORS || right.attr_type() == AttrType::VECTORS) {
    // 两边必须都是VECTOR类型
    if (left.attr_type() != AttrType::VECTORS || right.attr_type() != AttrType::VECTORS) {
      LOG_WARN("VECTOR type can only be compared with VECTOR type");
      return RC::INVALID_ARGUMENT;
    }

    // VECTOR只支持等值比较
    if (comp_ != EQUAL_TO && comp_ != NOT_EQUAL) {
      LOG_WARN("VECTOR type only supports EQUAL_TO and NOT_EQUAL comparison");
      return RC::INVALID_ARGUMENT;
    }
  }

  int cmp_result = left.compare(right);

  // 如果compare返回INT32_MAX,表示不支持的比较
  if (cmp_result == INT32_MAX) {
    LOG_WARN("unsupported comparison between types");
    return RC::INVALID_ARGUMENT;
  }

  result = false;
  switch (comp_) {
    case EQUAL_TO: {
      result = (0 == cmp_result);
    } break;
    case LESS_EQUAL: {
      result = (cmp_result <= 0);
    } break;
    case NOT_EQUAL: {
      result = (cmp_result != 0);
    } break;
    case LESS_THAN: {
      result = (cmp_result < 0);
    } break;
    case GREAT_EQUAL: {
      result = (cmp_result >= 0);
    } break;
    case GREAT_THAN: {
      result = (cmp_result > 0);
    } break;
    default: {
      LOG_WARN("unsupported comparison. %d", comp_);
      rc = RC::INTERNAL;
    } break;
  }

  return rc;
}

RC ComparisonExpr::try_get_value(Value &cell) const
{
  if (left_->type() == ExprType::VALUE && right_->type() == ExprType::VALUE) {
    ValueExpr *  left_value_expr  = static_cast<ValueExpr *>(left_.get());
    ValueExpr *  right_value_expr = static_cast<ValueExpr *>(right_.get());
    const Value &left_cell        = left_value_expr->get_value();
    const Value &right_cell       = right_value_expr->get_value();

    bool value = false;
    RC   rc    = compare_value(left_cell, right_cell, value);
    if (rc != RC::SUCCESS) {
      LOG_WARN("failed to compare tuple cells. rc=%s", strrc(rc));
    } else {
      cell.set_boolean(value);
    }
    return rc;
  }

  return RC::INVALID_ARGUMENT;
}

RC ComparisonExpr::get_value(const Tuple &tuple, Value &value) const
{
  Value left_value;
  Value right_value;

  RC rc = left_->get_value(tuple, left_value);
  if (rc != RC::SUCCESS) {
    LOG_WARN("failed to get value of left expression. rc=%s", strrc(rc));
    return rc;
  }
  rc = right_->get_value(tuple, right_value);
  if (rc != RC::SUCCESS) {
    LOG_WARN("failed to get value of right expression. rc=%s", strrc(rc));
    return rc;
  }

  bool bool_value = false;

  rc = compare_value(left_value, right_value, bool_value);
  if (rc == RC::SUCCESS) {
    value.set_boolean(bool_value);
  }
  return rc;
}

RC ComparisonExpr::eval(Chunk &chunk, vector<uint8_t> &select)
{
  RC     rc = RC::SUCCESS;
  Column left_column;
  Column right_column;

  rc = left_->get_column(chunk, left_column);
  if (rc != RC::SUCCESS) {
    LOG_WARN("failed to get value of left expression. rc=%s", strrc(rc));
    return rc;
  }
  rc = right_->get_column(chunk, right_column);
  if (rc != RC::SUCCESS) {
    LOG_WARN("failed to get value of right expression. rc=%s", strrc(rc));
    return rc;
  }
  if (left_column.attr_type() != right_column.attr_type()) {
    LOG_WARN("cannot compare columns with different types");
    return RC::INTERNAL;
  }
  if (left_column.attr_type() == AttrType::INTS) {
    rc = compare_column<int>(left_column, right_column, select);
  } else if (left_column.attr_type() == AttrType::FLOATS) {
    rc = compare_column<float>(left_column, right_column, select);
  } else if (left_column.attr_type() == AttrType::CHARS) {
    int rows = 0;
    if (left_column.column_type() == Column::Type::CONSTANT_COLUMN) {
      rows = right_column.count();
    } else {
      rows = left_column.count();
    }
    for (int i = 0; i < rows; ++i) {
      Value left_val = left_column.get_value(i);
      Value right_val = right_column.get_value(i);
      bool        result   = false;
      rc                   = compare_value(left_val, right_val, result);
      if (rc != RC::SUCCESS) {
        LOG_WARN("failed to compare tuple cells. rc=%s", strrc(rc));
        return rc;
      }
      select[i] &= result ? 1 : 0;
    }

  } else {
    LOG_WARN("unsupported data type %d", left_column.attr_type());
    return RC::INTERNAL;
  }
  return rc;
}

template <typename T>
RC ComparisonExpr::compare_column(const Column &left, const Column &right, vector<uint8_t> &result) const
{
  RC rc = RC::SUCCESS;

  bool left_const  = left.column_type() == Column::Type::CONSTANT_COLUMN;
  bool right_const = right.column_type() == Column::Type::CONSTANT_COLUMN;
  if (left_const && right_const) {
    compare_result<T, true, true>((T *)left.data(), (T *)right.data(), left.count(), result, comp_);
  } else if (left_const && !right_const) {
    compare_result<T, true, false>((T *)left.data(), (T *)right.data(), right.count(), result, comp_);
  } else if (!left_const && right_const) {
    compare_result<T, false, true>((T *)left.data(), (T *)right.data(), left.count(), result, comp_);
  } else {
    compare_result<T, false, false>((T *)left.data(), (T *)right.data(), left.count(), result, comp_);
  }
  return rc;
}

////////////////////////////////////////////////////////////////////////////////
ConjunctionExpr::ConjunctionExpr(Type type, vector<unique_ptr<Expression>> &children)
    : conjunction_type_(type), children_(std::move(children))
{}

RC ConjunctionExpr::get_value(const Tuple &tuple, Value &value) const
{
  RC rc = RC::SUCCESS;
  if (children_.empty()) {
    value.set_boolean(true);
    return rc;
  }

  Value tmp_value;
  for (const unique_ptr<Expression> &expr : children_) {
    rc = expr->get_value(tuple, tmp_value);
    if (rc != RC::SUCCESS) {
      LOG_WARN("failed to get value by child expression. rc=%s", strrc(rc));
      return rc;
    }
    bool bool_value = tmp_value.get_boolean();
    if ((conjunction_type_ == Type::AND && !bool_value) || (conjunction_type_ == Type::OR && bool_value)) {
      value.set_boolean(bool_value);
      return rc;
    }
  }

  bool default_value = (conjunction_type_ == Type::AND);
  value.set_boolean(default_value);
  return rc;
}

////////////////////////////////////////////////////////////////////////////////

ArithmeticExpr::ArithmeticExpr(ArithmeticExpr::Type type, Expression *left, Expression *right)
    : arithmetic_type_(type), left_(left), right_(right)
{}
ArithmeticExpr::ArithmeticExpr(ArithmeticExpr::Type type, unique_ptr<Expression> left, unique_ptr<Expression> right)
    : arithmetic_type_(type), left_(std::move(left)), right_(std::move(right))
{}

bool ArithmeticExpr::equal(const Expression &other) const
{
  if (this == &other) {
    return true;
  }
  if (type() != other.type()) {
    return false;
  }
  auto &other_arith_expr = static_cast<const ArithmeticExpr &>(other);
  return arithmetic_type_ == other_arith_expr.arithmetic_type() && left_->equal(*other_arith_expr.left_) &&
         right_->equal(*other_arith_expr.right_);
}
AttrType ArithmeticExpr::value_type() const
{
  if (!right_) {
    return left_->value_type();
  }

  if ((left_->value_type() == AttrType::INTS) &&
   (right_->value_type() == AttrType::INTS) &&
      arithmetic_type_ != Type::DIV) {
    return AttrType::INTS;
  }

  return AttrType::FLOATS;
}

RC ArithmeticExpr::calc_value(const Value &left_value, const Value &right_value, Value &value) const
{
  RC rc = RC::SUCCESS;

  const AttrType target_type = value_type();
  value.set_type(target_type);

  switch (arithmetic_type_) {
    case Type::ADD: {
      Value::add(left_value, right_value, value);
    } break;

    case Type::SUB: {
      Value::subtract(left_value, right_value, value);
    } break;

    case Type::MUL: {
      Value::multiply(left_value, right_value, value);
    } break;

    case Type::DIV: {
      Value::divide(left_value, right_value, value);
    } break;

    case Type::NEGATIVE: {
      Value::negative(left_value, value);
    } break;

    default: {
      rc = RC::INTERNAL;
      LOG_WARN("unsupported arithmetic type. %d", arithmetic_type_);
    } break;
  }
  return rc;
}

template <bool LEFT_CONSTANT, bool RIGHT_CONSTANT>
RC ArithmeticExpr::execute_calc(
    const Column &left, const Column &right, Column &result, Type type, AttrType attr_type) const
{
  RC rc = RC::SUCCESS;
  switch (type) {
    case Type::ADD: {
      if (attr_type == AttrType::INTS) {
        binary_operator<LEFT_CONSTANT, RIGHT_CONSTANT, int, AddOperator>(
            (int *)left.data(), (int *)right.data(), (int *)result.data(), result.capacity());
      } else if (attr_type == AttrType::FLOATS) {
        binary_operator<LEFT_CONSTANT, RIGHT_CONSTANT, float, AddOperator>(
            (float *)left.data(), (float *)right.data(), (float *)result.data(), result.capacity());
      } else {
        rc = RC::UNIMPLEMENTED;
      }
    } break;
    case Type::SUB:
      if (attr_type == AttrType::INTS) {
        binary_operator<LEFT_CONSTANT, RIGHT_CONSTANT, int, SubtractOperator>(
            (int *)left.data(), (int *)right.data(), (int *)result.data(), result.capacity());
      } else if (attr_type == AttrType::FLOATS) {
        binary_operator<LEFT_CONSTANT, RIGHT_CONSTANT, float, SubtractOperator>(
            (float *)left.data(), (float *)right.data(), (float *)result.data(), result.capacity());
      } else {
        rc = RC::UNIMPLEMENTED;
      }
      break;
    case Type::MUL:
      if (attr_type == AttrType::INTS) {
        binary_operator<LEFT_CONSTANT, RIGHT_CONSTANT, int, MultiplyOperator>(
            (int *)left.data(), (int *)right.data(), (int *)result.data(), result.capacity());
      } else if (attr_type == AttrType::FLOATS) {
        binary_operator<LEFT_CONSTANT, RIGHT_CONSTANT, float, MultiplyOperator>(
            (float *)left.data(), (float *)right.data(), (float *)result.data(), result.capacity());
      } else {
        rc = RC::UNIMPLEMENTED;
      }
      break;
    case Type::DIV:
      if (attr_type == AttrType::INTS) {
        binary_operator<LEFT_CONSTANT, RIGHT_CONSTANT, int, DivideOperator>(
            (int *)left.data(), (int *)right.data(), (int *)result.data(), result.capacity());
      } else if (attr_type == AttrType::FLOATS) {
        binary_operator<LEFT_CONSTANT, RIGHT_CONSTANT, float, DivideOperator>(
            (float *)left.data(), (float *)right.data(), (float *)result.data(), result.capacity());
      } else {
        rc = RC::UNIMPLEMENTED;
      }
      break;
    case Type::NEGATIVE:
      if (attr_type == AttrType::INTS) {
        unary_operator<LEFT_CONSTANT, int, NegateOperator>((int *)left.data(), (int *)result.data(), result.capacity());
      } else if (attr_type == AttrType::FLOATS) {
        unary_operator<LEFT_CONSTANT, float, NegateOperator>(
            (float *)left.data(), (float *)result.data(), result.capacity());
      } else {
        rc = RC::UNIMPLEMENTED;
      }
      break;
    default: rc = RC::UNIMPLEMENTED; break;
  }
  if (rc == RC::SUCCESS) {
    result.set_count(result.capacity());
  }
  return rc;
}

RC ArithmeticExpr::get_value(const Tuple &tuple, Value &value) const
{
  RC rc = RC::SUCCESS;

  Value left_value;
  Value right_value;

  rc = left_->get_value(tuple, left_value);
  if (rc != RC::SUCCESS) {
    LOG_WARN("failed to get value of left expression. rc=%s", strrc(rc));
    return rc;
  }
  rc = right_->get_value(tuple, right_value);
  if (rc != RC::SUCCESS) {
    LOG_WARN("failed to get value of right expression. rc=%s", strrc(rc));
    return rc;
  }
  return calc_value(left_value, right_value, value);
}

RC ArithmeticExpr::get_column(Chunk &chunk, Column &column)
{
  RC rc = RC::SUCCESS;
  if (pos_ != -1) {
    column.reference(chunk.column(pos_));
    return rc;
  }
  Column left_column;
  Column right_column;

  rc = left_->get_column(chunk, left_column);
  if (rc != RC::SUCCESS) {
    LOG_WARN("failed to get column of left expression. rc=%s", strrc(rc));
    return rc;
  }
  rc = right_->get_column(chunk, right_column);
  if (rc != RC::SUCCESS) {
    LOG_WARN("failed to get column of right expression. rc=%s", strrc(rc));
    return rc;
  }
  return calc_column(left_column, right_column, column);
}

RC ArithmeticExpr::calc_column(const Column &left_column, const Column &right_column, Column &column) const
{
  RC rc = RC::SUCCESS;

  const AttrType target_type = value_type();
  column.init(target_type, left_column.attr_len(), max(left_column.count(), right_column.count()));
  bool left_const  = left_column.column_type() == Column::Type::CONSTANT_COLUMN;
  bool right_const = right_column.column_type() == Column::Type::CONSTANT_COLUMN;
  if (left_const && right_const) {
    column.set_column_type(Column::Type::CONSTANT_COLUMN);
    rc = execute_calc<true, true>(left_column, right_column, column, arithmetic_type_, target_type);
  } else if (left_const && !right_const) {
    column.set_column_type(Column::Type::NORMAL_COLUMN);
    rc = execute_calc<true, false>(left_column, right_column, column, arithmetic_type_, target_type);
  } else if (!left_const && right_const) {
    column.set_column_type(Column::Type::NORMAL_COLUMN);
    rc = execute_calc<false, true>(left_column, right_column, column, arithmetic_type_, target_type);
  } else {
    column.set_column_type(Column::Type::NORMAL_COLUMN);
    rc = execute_calc<false, false>(left_column, right_column, column, arithmetic_type_, target_type);
  }
  return rc;
}

RC ArithmeticExpr::try_get_value(Value &value) const
{
  RC rc = RC::SUCCESS;

  Value left_value;
  Value right_value;

  rc = left_->try_get_value(left_value);
  if (rc != RC::SUCCESS) {
    LOG_WARN("failed to get value of left expression. rc=%s", strrc(rc));
    return rc;
  }

  if (right_) {
    rc = right_->try_get_value(right_value);
    if (rc != RC::SUCCESS) {
      LOG_WARN("failed to get value of right expression. rc=%s", strrc(rc));
      return rc;
    }
  }

  return calc_value(left_value, right_value, value);
}

////////////////////////////////////////////////////////////////////////////////

UnboundAggregateExpr::UnboundAggregateExpr(const char *aggregate_name, Expression *child)
    : aggregate_name_(aggregate_name), child_(child)
{}

UnboundAggregateExpr::UnboundAggregateExpr(const char *aggregate_name, unique_ptr<Expression> child)
    : aggregate_name_(aggregate_name), child_(std::move(child))
{}

////////////////////////////////////////////////////////////////////////////////
AggregateExpr::AggregateExpr(Type type, Expression *child) : aggregate_type_(type), child_(child) {}

AggregateExpr::AggregateExpr(Type type, unique_ptr<Expression> child) : aggregate_type_(type), child_(std::move(child))
{}

RC AggregateExpr::get_column(Chunk &chunk, Column &column)
{
  RC rc = RC::SUCCESS;
  if (pos_ != -1) {
    column.reference(chunk.column(pos_));
  } else {
    rc = RC::INTERNAL;
  }
  return rc;
}

bool AggregateExpr::equal(const Expression &other) const
{
  if (this == &other) {
    return true;
  }
  if (other.type() != type()) {
    return false;
  }
  const AggregateExpr &other_aggr_expr = static_cast<const AggregateExpr &>(other);
  return aggregate_type_ == other_aggr_expr.aggregate_type() && child_->equal(*other_aggr_expr.child());
}

unique_ptr<Aggregator> AggregateExpr::create_aggregator() const
{
  unique_ptr<Aggregator> aggregator;
  switch (aggregate_type_) {
    case Type::SUM: {
      aggregator = make_unique<SumAggregator>();
      break;
    }
    default: {
      ASSERT(false, "unsupported aggregate type");
      break;
    }
  }
  return aggregator;
}

RC AggregateExpr::get_value(const Tuple &tuple, Value &value) const
{
  return tuple.find_cell(TupleCellSpec(name()), value);
}

RC AggregateExpr::type_from_string(const char *type_str, AggregateExpr::Type &type)
{
  RC rc = RC::SUCCESS;
  if (0 == strcasecmp(type_str, "count")) {
    type = Type::COUNT;
  } else if (0 == strcasecmp(type_str, "sum")) {
    type = Type::SUM;
  } else if (0 == strcasecmp(type_str, "avg")) {
    type = Type::AVG;
  } else if (0 == strcasecmp(type_str, "max")) {
    type = Type::MAX;
  } else if (0 == strcasecmp(type_str, "min")) {
    type = Type::MIN;
  } else {
    rc = RC::INVALID_ARGUMENT;
  }
  return rc;
}

/////////////////////////////////////////////////////////////////////////////////
// FunctionExpr

static bool is_function_name(const string &func_name, const char *name)
{
  return 0 == strcasecmp(func_name.c_str(), name);
}

static bool is_vector_value(const Value &value)
{
  return value.attr_type() == AttrType::VECTORS && value.data() != nullptr &&
         value.length() > 0 && value.length() % static_cast<int>(sizeof(float)) == 0;
}

enum class VectorDistanceMethod
{
  EUCLIDEAN,
  COSINE,
  DOT,
};

static RC parse_distance_method(const string &method_name, VectorDistanceMethod &method)
{
  if (0 == strcasecmp(method_name.c_str(), "EUCLIDEAN") ||
      0 == strcasecmp(method_name.c_str(), "L2") ||
      0 == strcasecmp(method_name.c_str(), "L2_DISTANCE")) {
    method = VectorDistanceMethod::EUCLIDEAN;
    return RC::SUCCESS;
  }

  if (0 == strcasecmp(method_name.c_str(), "COSINE") ||
      0 == strcasecmp(method_name.c_str(), "COSINE_DISTANCE")) {
    method = VectorDistanceMethod::COSINE;
    return RC::SUCCESS;
  }

  if (0 == strcasecmp(method_name.c_str(), "DOT") ||
      0 == strcasecmp(method_name.c_str(), "INNER_PRODUCT")) {
    method = VectorDistanceMethod::DOT;
    return RC::SUCCESS;
  }

  LOG_WARN("unsupported vector distance method: %s", method_name.c_str());
  return RC::INVALID_ARGUMENT;
}

static RC distance_method_from_function(const string &func_name, VectorDistanceMethod &method)
{
  if (is_function_name(func_name, "L2_DISTANCE")) {
    method = VectorDistanceMethod::EUCLIDEAN;
    return RC::SUCCESS;
  }

  if (is_function_name(func_name, "COSINE_DISTANCE")) {
    method = VectorDistanceMethod::COSINE;
    return RC::SUCCESS;
  }

  if (is_function_name(func_name, "INNER_PRODUCT")) {
    method = VectorDistanceMethod::DOT;
    return RC::SUCCESS;
  }

  return RC::INVALID_ARGUMENT;
}

static RC calc_vector_distance(const Value &left, const Value &right, VectorDistanceMethod method, Value &result)
{
  if (!is_vector_value(left) || !is_vector_value(right)) {
    LOG_WARN("vector distance arguments must be vectors");
    return RC::INVALID_ARGUMENT;
  }

  if (left.length() != right.length()) {
    LOG_WARN("vector distance arguments have different dimensions. left=%d, right=%d", left.length(), right.length());
    return RC::INVALID_ARGUMENT;
  }

  const int    dim        = left.length() / static_cast<int>(sizeof(float));
  const float *left_data  = reinterpret_cast<const float *>(left.data());
  const float *right_data = reinterpret_cast<const float *>(right.data());

  double dot = 0.0;
  double left_norm = 0.0;
  double right_norm = 0.0;
  double squared_l2 = 0.0;

  for (int i = 0; i < dim; i++) {
    const double left_val = left_data[i];
    const double right_val = right_data[i];
    dot += left_val * right_val;
    left_norm += left_val * left_val;
    right_norm += right_val * right_val;

    const double diff = left_val - right_val;
    squared_l2 += diff * diff;
  }

  float distance = 0.0F;
  switch (method) {
    case VectorDistanceMethod::EUCLIDEAN: {
      distance = static_cast<float>(sqrt(squared_l2));
    } break;

    case VectorDistanceMethod::COSINE: {
      if (left_norm <= 0.0 || right_norm <= 0.0) {
        LOG_WARN("cosine distance is undefined for zero vector");
        return RC::INVALID_ARGUMENT;
      }
      distance = static_cast<float>(1.0 - dot / (sqrt(left_norm) * sqrt(right_norm)));
    } break;

    case VectorDistanceMethod::DOT: {
      distance = static_cast<float>(dot);
    } break;
  }

  result.set_float(distance);
  return RC::SUCCESS;
}

static RC calc_function_value(const string &func_name, const vector<Value> &arg_values, Value &value)
{
  if (is_function_name(func_name, "STRING_TO_VECTOR")) {
    if (arg_values.size() != 1) {
      LOG_WARN("STRING_TO_VECTOR requires exactly 1 argument");
      return RC::INVALID_ARGUMENT;
    }

    const Value &arg_value = arg_values[0];
    if (arg_value.attr_type() != AttrType::CHARS) {
      LOG_WARN("STRING_TO_VECTOR argument must be a string");
      return RC::INVALID_ARGUMENT;
    }

    value.set_vector_from_str(arg_value.get_string().c_str());
    if (!is_vector_value(value)) {
      LOG_WARN("failed to parse vector from string: %s", arg_value.get_string().c_str());
      return RC::INVALID_ARGUMENT;
    }

    return RC::SUCCESS;
  }

  if (is_function_name(func_name, "VECTOR_TO_STRING")) {
    if (arg_values.size() != 1) {
      LOG_WARN("VECTOR_TO_STRING requires exactly 1 argument");
      return RC::INVALID_ARGUMENT;
    }

    const Value &arg_value = arg_values[0];
    if (!is_vector_value(arg_value)) {
      LOG_WARN("VECTOR_TO_STRING argument must be a vector");
      return RC::INVALID_ARGUMENT;
    }

    value.set_string(arg_value.to_string().c_str());
    return RC::SUCCESS;
  }

  if (is_function_name(func_name, "DISTANCE")) {
    if (arg_values.size() != 3) {
      LOG_WARN("DISTANCE requires exactly 3 arguments");
      return RC::INVALID_ARGUMENT;
    }

    const Value &left_value   = arg_values[0];
    const Value &right_value  = arg_values[1];
    const Value &method_value = arg_values[2];
    if (method_value.attr_type() != AttrType::CHARS) {
      LOG_WARN("DISTANCE method argument must be a string");
      return RC::INVALID_ARGUMENT;
    }

    VectorDistanceMethod method;
    RC rc = parse_distance_method(method_value.get_string(), method);
    if (OB_FAIL(rc)) {
      return rc;
    }

    return calc_vector_distance(left_value, right_value, method, value);
  }

  VectorDistanceMethod method;
  if (OB_SUCC(distance_method_from_function(func_name, method))) {
    if (arg_values.size() != 2) {
      LOG_WARN("%s requires exactly 2 arguments", func_name.c_str());
      return RC::INVALID_ARGUMENT;
    }

    return calc_vector_distance(arg_values[0], arg_values[1], method, value);
  }

  LOG_WARN("unknown function: %s", func_name.c_str());
  return RC::UNIMPLEMENTED;
}

AttrType FunctionExpr::value_type() const
{
  if (is_function_name(func_name_, "STRING_TO_VECTOR")) {
    return AttrType::VECTORS;
  }

  if (is_function_name(func_name_, "VECTOR_TO_STRING")) {
    return AttrType::CHARS;
  }

  if (is_function_name(func_name_, "DISTANCE") ||
      is_function_name(func_name_, "L2_DISTANCE") ||
      is_function_name(func_name_, "COSINE_DISTANCE") ||
      is_function_name(func_name_, "INNER_PRODUCT")) {
    return AttrType::FLOATS;
  }

  return AttrType::UNDEFINED;
}

int FunctionExpr::value_length() const
{
  if (is_function_name(func_name_, "STRING_TO_VECTOR") ||
      is_function_name(func_name_, "VECTOR_TO_STRING")) {
    return -1;
  }

  if (value_type() == AttrType::FLOATS) {
    return sizeof(float);
  }

  return -1;
}

RC FunctionExpr::get_value(const Tuple &tuple, Value &value) const
{
  vector<Value> arg_values;
  arg_values.reserve(args_.size());
  for (const unique_ptr<Expression> &arg : args_) {
    Value arg_value;
    RC rc = arg->get_value(tuple, arg_value);
    if (OB_FAIL(rc)) {
      return rc;
    }
    arg_values.emplace_back(std::move(arg_value));
  }

  return calc_function_value(func_name_, arg_values, value);
}

RC FunctionExpr::try_get_value(Value &value) const
{
  class EmptyTuple : public Tuple
  {
  public:
    int cell_num() const override { return 0; }
    RC cell_at(int, Value &) const override { return RC::INTERNAL; }
    RC spec_at(int, TupleCellSpec &) const override { return RC::INTERNAL; }
    RC find_cell(const TupleCellSpec &, Value &) const override { return RC::INTERNAL; }
  };

  EmptyTuple tuple;
  return get_value(tuple, value);
}

RC FunctionExpr::get_column(Chunk &chunk, Column &column)
{
  vector<unique_ptr<Column>> arg_columns;
  arg_columns.reserve(args_.size());
  for (unique_ptr<Expression> &arg : args_) {
    auto arg_column = make_unique<Column>();
    RC rc = arg->get_column(chunk, *arg_column);
    if (OB_FAIL(rc)) {
      return rc;
    }
    arg_columns.emplace_back(std::move(arg_column));
  }

  vector<Value> values;
  values.reserve(chunk.rows());

  int attr_len = value_length();
  for (int i = 0; i < chunk.rows(); i++) {
    vector<Value> arg_values;
    arg_values.reserve(arg_columns.size());
    for (const unique_ptr<Column> &arg_column : arg_columns) {
      arg_values.emplace_back(arg_column->get_value(i));
    }

    Value value;
    RC rc = calc_function_value(func_name_, arg_values, value);
    if (OB_FAIL(rc)) {
      return rc;
    }
    attr_len = std::max(attr_len, value.length());
    values.emplace_back(std::move(value));
  }

  if (attr_len <= 0) {
    attr_len = 1;
  }

  column.init(value_type(), attr_len, chunk.rows());
  for (const Value &value : values) {
    RC rc = column.append_value(value);
    if (OB_FAIL(rc)) {
      return rc;
    }
  }

  return RC::SUCCESS;
}
