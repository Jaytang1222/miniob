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

#include "sql/executor/alter_table_executor.h"

#include "common/log/log.h"
#include "event/session_event.h"
#include "event/sql_event.h"
#include "session/session.h"
#include "sql/stmt/alter_table_stmt.h"
#include "storage/db/db.h"
#include "storage/table/table.h"
#include "storage/field/field_meta.h"

RC AlterTableExecutor::execute(SQLStageEvent *sql_event)
{
  Stmt    *stmt    = sql_event->stmt();
  Session *session = sql_event->session_event()->session();
  ASSERT(stmt->type() == StmtType::ALTER_TABLE,
      "alter table executor can not run this command: %d",
      static_cast<int>(stmt->type()));

  AlterTableStmt *alter_table_stmt = static_cast<AlterTableStmt *>(stmt);

  const char *table_name = alter_table_stmt->table_name().c_str();
  Db         *db         = session->get_current_db();
  Table      *table      = db->find_table(table_name);

  if (table == nullptr) {
    LOG_WARN("Table '%s' does not exist", table_name);
    return RC::SCHEMA_TABLE_NOT_EXIST;
  }

  RC rc = RC::SUCCESS;

  // 根据操作类型分发到不同的处理函数
  switch (alter_table_stmt->action()) {
    case AlterTableAction::ADD_COLUMN: {
      rc = execute_add_column(table, alter_table_stmt);
    } break;

    case AlterTableAction::DROP_COLUMN: {
      rc = execute_drop_column(table, alter_table_stmt);
    } break;

    case AlterTableAction::RENAME_COLUMN: {
      rc = execute_rename_column(table, alter_table_stmt);
    } break;

    case AlterTableAction::MODIFY_COLUMN: {
      rc = execute_modify_column(table, alter_table_stmt);
    } break;

    default: {
      LOG_WARN("Unknown alter table action: %d", static_cast<int>(alter_table_stmt->action()));
      rc = RC::INVALID_ARGUMENT;
    } break;
  }

  return rc;
}

RC AlterTableExecutor::execute_add_column(Table *table, AlterTableStmt *stmt)
{
  const AttrInfoSqlNode &attr_info = stmt->attr_info();

  // 构造 FieldMeta
  // field_id 将在 TableMeta::add_field 中自动计算
  FieldMeta field_meta;
  RC        rc = field_meta.init(attr_info.name.c_str(), attr_info.type, 0 /*offset*/, attr_info.length, true /*visible*/, 0 /*field_id, will be set in add_field*/);
  if (rc != RC::SUCCESS) {
    LOG_WARN("Failed to initialize field meta for field '%s'", attr_info.name.c_str());
    return rc;
  }

  // 调用 Table 的方法添加字段
  rc = table->alter_table_add_column(field_meta);
  if (rc != RC::SUCCESS) {
    LOG_WARN("Failed to add column '%s' to table '%s'", attr_info.name.c_str(), table->name());
    return rc;
  }

  LOG_INFO("Successfully added column '%s' to table '%s'", attr_info.name.c_str(), table->name());
  return RC::SUCCESS;
}

RC AlterTableExecutor::execute_drop_column(Table *table, AlterTableStmt *stmt)
{
  const string &field_name = stmt->old_attr_name();

  // 调用 Table 的方法删除字段
  RC rc = table->alter_table_drop_column(field_name.c_str());
  if (rc != RC::SUCCESS) {
    LOG_WARN("Failed to drop column '%s' from table '%s'", field_name.c_str(), table->name());
    return rc;
  }

  LOG_INFO("Successfully dropped column '%s' from table '%s'", field_name.c_str(), table->name());
  return RC::SUCCESS;
}

RC AlterTableExecutor::execute_rename_column(Table *table, AlterTableStmt *stmt)
{
  const string &old_name = stmt->old_attr_name();
  const string &new_name = stmt->new_attr_name();

  // 调用 Table 的方法重命名字段
  RC rc = table->alter_table_rename_column(old_name.c_str(), new_name.c_str());
  if (rc != RC::SUCCESS) {
    LOG_WARN("Failed to rename column '%s' to '%s' in table '%s'", old_name.c_str(), new_name.c_str(), table->name());
    return rc;
  }

  LOG_INFO("Successfully renamed column '%s' to '%s' in table '%s'", old_name.c_str(), new_name.c_str(), table->name());
  return RC::SUCCESS;
}

RC AlterTableExecutor::execute_modify_column(Table *table, AlterTableStmt *stmt)
{
  const string          &field_name = stmt->old_attr_name();
  const AttrInfoSqlNode &attr_info  = stmt->attr_info();

  // 构造新的 FieldMeta
  // field_id 将在 TableMeta::modify_field 中保持不变
  FieldMeta new_field_meta;
  RC        rc = new_field_meta.init(attr_info.name.c_str(), attr_info.type, 0 /*offset*/, attr_info.length, true /*visible*/, 0 /*field_id, will be preserved*/);
  if (rc != RC::SUCCESS) {
    LOG_WARN("Failed to initialize field meta for field '%s'", attr_info.name.c_str());
    return rc;
  }

  // 调用 Table 的方法修改字段
  rc = table->alter_table_modify_column(field_name.c_str(), new_field_meta);
  if (rc != RC::SUCCESS) {
    LOG_WARN("Failed to modify column '%s' in table '%s'", field_name.c_str(), table->name());
    return rc;
  }

  LOG_INFO("Successfully modified column '%s' in table '%s'", field_name.c_str(), table->name());
  return RC::SUCCESS;
}
