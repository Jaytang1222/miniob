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
// Created by Kiro on 2026/5/12.
//

#pragma once

#include "sql/stmt/stmt.h"
#include "sql/parser/parse_defs.h"

class Db;

/**
 * @brief 表示 ALTER TABLE 的语句
 * @ingroup Statement
 * @details 用于修改已存在表的结构，包括添加、删除、重命名、修改字段等操作
 */
class AlterTableStmt : public Stmt
{
public:
  AlterTableStmt(const string &table_name, AlterTableAction action, const AttrInfoSqlNode &attr_info,
      const string &old_attr_name, const string &new_attr_name)
      : table_name_(table_name),
        action_(action),
        attr_info_(attr_info),
        old_attr_name_(old_attr_name),
        new_attr_name_(new_attr_name)
  {}
  virtual ~AlterTableStmt() = default;

  StmtType type() const override { return StmtType::ALTER_TABLE; }

  const string         &table_name() const { return table_name_; }
  AlterTableAction      action() const { return action_; }
  const AttrInfoSqlNode &attr_info() const { return attr_info_; }
  const string         &old_attr_name() const { return old_attr_name_; }
  const string         &new_attr_name() const { return new_attr_name_; }

  static RC create(Db *db, const AlterTableSqlNode &alter_table, Stmt *&stmt);

private:
  string           table_name_;      ///< 要修改的表名
  AlterTableAction action_;          ///< 操作类型
  AttrInfoSqlNode  attr_info_;       ///< 字段信息（用于 ADD_COLUMN 和 MODIFY_COLUMN）
  string           old_attr_name_;   ///< 旧字段名（用于 DROP_COLUMN、RENAME_COLUMN 和 MODIFY_COLUMN）
  string           new_attr_name_;   ///< 新字段名（用于 RENAME_COLUMN）
};
