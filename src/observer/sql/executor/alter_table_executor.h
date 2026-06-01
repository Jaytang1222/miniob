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

#include "common/sys/rc.h"

class SQLStageEvent;

/**
 * @brief ALTER TABLE 的执行器
 * @ingroup Executor
 * @details 执行 ALTER TABLE 语句，修改表结构
 */
class AlterTableExecutor
{
public:
  AlterTableExecutor()          = default;
  virtual ~AlterTableExecutor() = default;

  RC execute(SQLStageEvent *sql_event);

private:
  RC execute_add_column(class Table *table, class AlterTableStmt *stmt);
  RC execute_drop_column(class Table *table, class AlterTableStmt *stmt);
  RC execute_rename_column(class Table *table, class AlterTableStmt *stmt);
  RC execute_modify_column(class Table *table, class AlterTableStmt *stmt);
};
