/* Copyright (c) 2021 OceanBase and/or its affiliates. All rights reserved.
miniob is licensed under Mulan PSL v2.
You can use this software according to the terms and conditions of Mulan PSL v2.
You may obtain a copy of Mulan PSL v2 at:
         http://license.coscl.org.cn/MulanPSL2
THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
See the Mulan PSL v2 for more details. */

#include "common/type/vector_type.h"
#include "common/log/log.h"
#include "common/value.h"
#include "common/lang/sstream.h"

#include <stdint.h>
#include <string.h>

int VectorType::compare(const Value &left, const Value &right) const
{
  if (left.attr_type() != AttrType::VECTORS || right.attr_type() != AttrType::VECTORS) {
    return INT32_MAX;
  }

  if (left.length() != right.length()) {
    return INT32_MAX;
  }

  const int cmp = memcmp(left.data(), right.data(), left.length());
  if (cmp == 0) {
    return 0;
  }

  return cmp < 0 ? -1 : 1;
}

RC VectorType::to_string(const Value &val, string &result) const
{
  if (val.attr_type() != AttrType::VECTORS) {
    return RC::INVALID_ARGUMENT;
  }

  if (val.data() == nullptr || val.length() <= 0 || val.length() % sizeof(float) != 0) {
    return RC::INVALID_ARGUMENT;
  }

  const float *data = reinterpret_cast<const float *>(val.data());
  int          dim  = val.length() / sizeof(float);

  stringstream ss;
  ss << "[";
  for (int i = 0; i < dim; i++) {
    if (i > 0) {
      ss << ",";
    }
    ss << data[i];
  }
  ss << "]";

  result = ss.str();
  return RC::SUCCESS;
}

RC VectorType::set_value_from_str(Value &val, const string &data) const
{
  val.set_vector_from_str(data.c_str());
  if (val.attr_type() != AttrType::VECTORS || val.length() <= 0 || val.length() % sizeof(float) != 0) {
    return RC::INVALID_ARGUMENT;
  }
  return RC::SUCCESS;
}
