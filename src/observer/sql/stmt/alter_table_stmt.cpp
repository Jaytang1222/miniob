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

#include "sql/stmt/alter_table_stmt.h"
#include "storage/db/db.h"
#include "storage/table/table.h"
#include "common/log/log.h"
#include "event/sql_debug.h"

RC AlterTableStmt::create(Db *db, const AlterTableSqlNode &alter_table, Stmt *&stmt)
{
  // 1. 检查表是否存在
  Table *table = db->find_table(alter_table.relation_name.c_str());
  if (table == nullptr) {
    LOG_WARN("Table '%s' does not exist", alter_table.relation_name.c_str());
    return RC::SCHEMA_TABLE_NOT_EXIST;
  }

  const TableMeta &table_meta = table->table_meta();

  // 2. 根据操作类型进行语义检查
  switch (alter_table.action) {
    case AlterTableAction::ADD_COLUMN: {
      // 检查字段是否已存在
      if (table_meta.field(alter_table.attr_info.name.c_str()) != nullptr) {
        LOG_WARN("Field '%s' already exists in table '%s'", 
                 alter_table.attr_info.name.c_str(), 
                 alter_table.relation_name.c_str());
        return RC::EXIST;
      }

      // 检查字段名是否为系统保留字段
      if (table_meta.trx_field() != nullptr && 
          alter_table.attr_info.name == table_meta.trx_field()->name()) {
        LOG_WARN("Field name '%s' is reserved for system use", alter_table.attr_info.name.c_str());
        return RC::INVALID_ARGUMENT;
      }

      sql_debug("alter table add column: table=%s, field=%s, type=%d, length=%d",
                alter_table.relation_name.c_str(),
                alter_table.attr_info.name.c_str(),
                static_cast<int>(alter_table.attr_info.type),
                alter_table.attr_info.length);
    } break;

    case AlterTableAction::DROP_COLUMN: {
      // 检查字段是否存在
      const FieldMeta *field = table_meta.field(alter_table.old_attr_name.c_str());
      if (field == nullptr) {
        LOG_WARN("Field '%s' does not exist in table '%s'", 
                 alter_table.old_attr_name.c_str(), 
                 alter_table.relation_name.c_str());
        return RC::SCHEMA_FIELD_NOT_EXIST;
      }

      // 检查是否为系统字段
      if (table_meta.trx_field() != nullptr && field == table_meta.trx_field()) {
        LOG_WARN("Cannot drop system field '%s'", alter_table.old_attr_name.c_str());
        return RC::INVALID_ARGUMENT;
      }

      // 检查字段是否有索引
      if (table_meta.find_index_by_field(alter_table.old_attr_name.c_str()) != nullptr) {
        LOG_WARN("Cannot drop field '%s' because it has an index", alter_table.old_attr_name.c_str());
        return RC::INVALID_ARGUMENT;
      }

      // 检查是否为主键字段
      const vector<string> &primary_keys = table_meta.primary_keys();
      for (const string &pk : primary_keys) {
        if (pk == alter_table.old_attr_name) {
          LOG_WARN("Cannot drop primary key field '%s'", alter_table.old_attr_name.c_str());
          return RC::INVALID_ARGUMENT;
        }
      }

      sql_debug("alter table drop column: table=%s, field=%s",
                alter_table.relation_name.c_str(),
                alter_table.old_attr_name.c_str());
    } break;

    case AlterTableAction::RENAME_COLUMN: {
      // 检查旧字段是否存在
      const FieldMeta *old_field = table_meta.field(alter_table.old_attr_name.c_str());
      if (old_field == nullptr) {
        LOG_WARN("Field '%s' does not exist in table '%s'", 
                 alter_table.old_attr_name.c_str(), 
                 alter_table.relation_name.c_str());
        return RC::SCHEMA_FIELD_NOT_EXIST;
      }

      // 检查新字段名是否已存在
      if (table_meta.field(alter_table.new_attr_name.c_str()) != nullptr) {
        LOG_WARN("Field '%s' already exists in table '%s'", 
                 alter_table.new_attr_name.c_str(), 
                 alter_table.relation_name.c_str());
        return RC::EXIST;
      }

      // 检查是否为系统字段
      if (table_meta.trx_field() != nullptr && old_field == table_meta.trx_field()) {
        LOG_WARN("Cannot rename system field '%s'", alter_table.old_attr_name.c_str());
        return RC::INVALID_ARGUMENT;
      }

      sql_debug("alter table rename column: table=%s, old_field=%s, new_field=%s",
                alter_table.relation_name.c_str(),
                alter_table.old_attr_name.c_str(),
                alter_table.new_attr_name.c_str());
    } break;

    case AlterTableAction::MODIFY_COLUMN: {
      // 检查字段是否存在
      const FieldMeta *field = table_meta.field(alter_table.old_attr_name.c_str());
      if (field == nullptr) {
        LOG_WARN("Field '%s' does not exist in table '%s'", 
                 alter_table.old_attr_name.c_str(), 
                 alter_table.relation_name.c_str());
        return RC::SCHEMA_FIELD_NOT_EXIST;
      }

      // 检查是否为系统字段
      if (table_meta.trx_field() != nullptr && field == table_meta.trx_field()) {
        LOG_WARN("Cannot modify system field '%s'", alter_table.old_attr_name.c_str());
        return RC::INVALID_ARGUMENT;
      }

      // 检查字段是否有索引（类型修改可能影响索引）
      if (table_meta.find_index_by_field(alter_table.old_attr_name.c_str()) != nullptr) {
        LOG_WARN("Cannot modify field '%s' because it has an index", alter_table.old_attr_name.c_str());
        return RC::INVALID_ARGUMENT;
      }

      // 检查是否为主键字段
      const vector<string> &primary_keys = table_meta.primary_keys();
      for (const string &pk : primary_keys) {
        if (pk == alter_table.old_attr_name) {
          LOG_WARN("Cannot modify primary key field '%s'", alter_table.old_attr_name.c_str());
          return RC::INVALID_ARGUMENT;
        }
      }

      sql_debug("alter table modify column: table=%s, field=%s, new_type=%d, new_length=%d",
                alter_table.relation_name.c_str(),
                alter_table.old_attr_name.c_str(),
                static_cast<int>(alter_table.attr_info.type),
                alter_table.attr_info.length);
    } break;

    default: {
      LOG_WARN("Unknown alter table action: %d", static_cast<int>(alter_table.action));
      return RC::INVALID_ARGUMENT;
    }
  }

  // 3. 创建 Stmt 对象
  stmt = new AlterTableStmt(alter_table.relation_name, alter_table.action, alter_table.attr_info,
      alter_table.old_attr_name, alter_table.new_attr_name);

  return RC::SUCCESS;
}
