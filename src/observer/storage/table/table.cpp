/* Copyright (c) 2021 Xie Meiyi(xiemeiyi@hust.edu.cn) and OceanBase and/or its affiliates. All rights reserved.
miniob is licensed under Mulan PSL v2.
You can use this software according to the terms and conditions of the Mulan PSL v2.
You may obtain a copy of Mulan PSL v2 at:
         http://license.coscl.org.cn/MulanPSL2
THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
See the Mulan PSL v2 for more details. */

//
// Created by Meiyi & Wangyunlai on 2021/5/13.
//

#include <limits.h>
#include <string.h>

#include "common/defs.h"
#include "common/lang/string.h"
#include "common/lang/span.h"
#include "common/lang/algorithm.h"
#include "common/log/log.h"
#include "common/global_context.h"
#include "storage/db/db.h"
#include "storage/buffer/disk_buffer_pool.h"
#include "storage/common/condition_filter.h"
#include "storage/common/meta_util.h"
#include "storage/index/bplus_tree_index.h"
#include "storage/index/index.h"
#include "storage/record/record_manager.h"
#include "storage/table/table.h"
#include "storage/trx/trx.h"
#include "storage/record/heap_record_scanner.h"
#include "storage/record/lsm_record_scanner.h"
#include "storage/table/heap_table_engine.h"
#include "storage/table/lsm_table_engine.h"

Table::~Table()
{
  if (lob_handler_ != nullptr) {
    delete lob_handler_;
    lob_handler_ = nullptr;
  }
}

RC Table::create(Db *db, int32_t table_id, const char *path, const char *name, const char *base_dir,
    span<const AttrInfoSqlNode> attributes, const vector<string> &primary_keys, StorageFormat storage_format, StorageEngine storage_engine)
{
  if (table_id < 0) {
    LOG_WARN("invalid table id. table_id=%d, table_name=%s", table_id, name);
    return RC::INVALID_ARGUMENT;
  }

  if (common::is_blank(name)) {
    LOG_WARN("Name cannot be empty");
    return RC::INVALID_ARGUMENT;
  }
  LOG_INFO("Begin to create table %s:%s", base_dir, name);

  if (attributes.size() == 0) {
    LOG_WARN("Invalid arguments. table_name=%s, attribute_count=%d", name, attributes.size());
    return RC::INVALID_ARGUMENT;
  }

  RC rc = RC::SUCCESS;

  // 使用 table_name.table记录一个表的元数据
  // 判断表文件是否已经存在
  int fd = ::open(path, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
  if (fd < 0) {
    if (EEXIST == errno) {
      LOG_ERROR("Failed to create table file, it has been created. %s, EEXIST, %s", path, strerror(errno));
      return RC::SCHEMA_TABLE_EXIST;
    }
    LOG_ERROR("Create table file failed. filename=%s, errmsg=%d:%s", path, errno, strerror(errno));
    return RC::IOERR_OPEN;
  }

  close(fd);

  // 创建文件
  const vector<FieldMeta> *trx_fields = db->trx_kit().trx_fields();
  if ((rc = table_meta_.init(table_id, name, trx_fields, attributes, primary_keys, storage_format, storage_engine)) != RC::SUCCESS) {
    LOG_ERROR("Failed to init table meta. name:%s, ret:%d", name, rc);
    return rc;  // delete table file
  }

  fstream fs;
  fs.open(path, ios_base::out | ios_base::binary);
  if (!fs.is_open()) {
    LOG_ERROR("Failed to open file for write. file name=%s, errmsg=%s", path, strerror(errno));
    return RC::IOERR_OPEN;
  }

  // 记录元数据到文件中
  table_meta_.serialize(fs);
  fs.close();

  db_       = db;

  string             data_file = table_data_file(base_dir, name);
  BufferPoolManager &bpm       = db->buffer_pool_manager();
  rc                           = bpm.create_file(data_file.c_str());
  if (rc != RC::SUCCESS) {
    LOG_ERROR("Failed to create disk buffer pool of data file. file name=%s", data_file.c_str());
    return rc;
  }

  if (table_meta_.storage_engine() == StorageEngine::HEAP) {
    engine_ = make_unique<HeapTableEngine>(&table_meta_, db_, this);
  } else if (table_meta_.storage_engine() == StorageEngine::LSM) {
    engine_ = make_unique<LsmTableEngine>(&table_meta_, db_, this);
  } else {
    rc = RC::UNSUPPORTED;
    LOG_WARN("Unsupported storage engine type: %d", table_meta_.storage_engine());
    return rc;
  }
  rc = engine_->open();
  if (rc != RC::SUCCESS) {
    LOG_WARN("Failed to open table %s due to engine open failed.", data_file.c_str());
    return rc;
  }

  LOG_INFO("Successfully create table %s:%s", base_dir, name);
  return rc;
}

RC Table::open(Db *db, const char *meta_file, const char *base_dir)
{
  // 加载元数据文件
  fstream fs;
  string  meta_file_path = string(base_dir) + common::FILE_PATH_SPLIT_STR + meta_file;
  fs.open(meta_file_path, ios_base::in | ios_base::binary);
  if (!fs.is_open()) {
    LOG_ERROR("Failed to open meta file for read. file name=%s, errmsg=%s", meta_file_path.c_str(), strerror(errno));
    return RC::IOERR_OPEN;
  }
  if (table_meta_.deserialize(fs) < 0) {
    LOG_ERROR("Failed to deserialize table meta. file name=%s", meta_file_path.c_str());
    fs.close();
    return RC::INTERNAL;
  }
  fs.close();

  db_       = db;

  // // 加载数据文件
  // RC rc = init_record_handler(base_dir);
  // if (rc != RC::SUCCESS) {
  //   LOG_ERROR("Failed to open table %s due to init record handler failed.", base_dir);
  //   // don't need to remove the data_file
  //   return rc;
  // }
  RC rc = RC::SUCCESS;

  if (table_meta_.storage_engine() == StorageEngine::HEAP) {
    engine_ = make_unique<HeapTableEngine>(&table_meta_, db_, this);
  }  else if (table_meta_.storage_engine() == StorageEngine::LSM) {
    engine_ = make_unique<LsmTableEngine>(&table_meta_, db_, this);
  } else {
    rc = RC::UNSUPPORTED;
    LOG_ERROR("Unsupported storage engine type: %d", table_meta_.storage_engine());
    return rc;
  }

  rc = engine_->open();
  if (rc != RC::SUCCESS) {
    LOG_ERROR("Failed to open table %s due to engine open failed.", base_dir);
    return rc;
  }

  return rc;
}

RC Table::insert_record(Record &record)
{
  return engine_->insert_record(record);
}

RC Table::insert_chunk(const Chunk& chunk)
{
  return engine_->insert_chunk(chunk);
}

RC Table::visit_record(const RID &rid, function<bool(Record &)> visitor)
{
  return engine_->visit_record(rid, visitor);
}

RC Table::insert_record_with_trx(Record &record, Trx *trx)
{
  return engine_->insert_record_with_trx(record, trx);
}
RC Table::delete_record_with_trx(const Record &record, Trx *trx)
{
  return engine_->delete_record_with_trx(record, trx);
}

RC Table::update_record_with_trx(const Record &old_record, const Record &new_record, Trx* trx)
{
  return engine_->update_record_with_trx(old_record, new_record, trx);
}

RC Table::get_record(const RID &rid, Record &record)
{
  return engine_->get_record(rid, record);
}

const char *Table::name() const { return table_meta_.name(); }

const TableMeta &Table::table_meta() const { return table_meta_; }

RC Table::make_record(int value_num, const Value *values, Record &record)
{
  RC rc = RC::SUCCESS;
  // 检查字段类型是否一致
  if (value_num + table_meta_.sys_field_num() != table_meta_.field_num()) {
    LOG_WARN("Input values don't match the table's schema, table name:%s", table_meta_.name());
    return RC::SCHEMA_FIELD_MISSING;
  }

  const int normal_field_start_index = table_meta_.sys_field_num();
  // 复制所有字段的值
  int   record_size = table_meta_.record_size();
  char *record_data = (char *)malloc(record_size);
  memset(record_data, 0, record_size);

  for (int i = 0; i < value_num && OB_SUCC(rc); i++) {
    const FieldMeta *field = table_meta_.field(i + normal_field_start_index);
    const Value &    value = values[i];
    if (field->type() != value.attr_type()) {
      Value real_value;
      rc = Value::cast_to(value, field->type(), real_value);
      if (OB_FAIL(rc)) {
        LOG_WARN("failed to cast value. table name:%s,field name:%s,value:%s ",
            table_meta_.name(), field->name(), value.to_string().c_str());
        break;
      }
      rc = set_value_to_record(record_data, real_value, field);
    } else {
      rc = set_value_to_record(record_data, value, field);
    }
  }
  if (OB_FAIL(rc)) {
    LOG_WARN("failed to make record. table name:%s", table_meta_.name());
    free(record_data);
    return rc;
  }

  record.set_data_owner(record_data, record_size);
  return RC::SUCCESS;
}

RC Table::set_value_to_record(char *record_data, const Value &value, const FieldMeta *field)
{
  size_t       copy_len = field->len();
  const size_t data_len = value.length();
  if (field->type() == AttrType::CHARS) {
    if (copy_len > data_len) {
      copy_len = data_len + 1;
    }
  }
  memcpy(record_data + field->offset(), value.data(), copy_len);
  return RC::SUCCESS;
}

RC Table::get_record_scanner(RecordScanner *&scanner, Trx *trx, ReadWriteMode mode)
{
  return engine_->get_record_scanner(scanner, trx, mode);
}

RC Table::get_chunk_scanner(ChunkFileScanner &scanner, Trx *trx, ReadWriteMode mode)
{
  return engine_->get_chunk_scanner(scanner, trx, mode);
}

RC Table::create_index(Trx *trx, const FieldMeta *field_meta, const char *index_name)
{
  return engine_->create_index(trx, field_meta, index_name);
}

RC Table::delete_record(const Record &record)
{
  return engine_->delete_record(record);
}

Index *Table::find_index(const char *index_name) const
{
  return engine_->find_index(index_name);
}
Index *Table::find_index_by_field(const char *field_name) const
{
  return engine_->find_index_by_field(field_name);
}

RC Table::sync()
{
  return engine_->sync();
}


// ALTER TABLE 相关方法实现

RC Table::alter_table_add_column(const FieldMeta &field_meta)
{
  // 注意：MiniOB 使用定长记录存储，每个页面的 record_size 是固定的
  // ADD COLUMN 需要重建整个表的数据文件

  // 1. 先收集并删除所有现有记录，然后更新元数据，最后插入扩展后的记录
  RC rc = migrate_data_for_add_column(field_meta);
  if (rc != RC::SUCCESS) {
    LOG_WARN("Failed to migrate data for add column");
    return rc;
  }

  // 2. 持久化元数据
  rc = sync();
  if (rc != RC::SUCCESS) {
    LOG_WARN("Failed to sync table meta after adding column");
    return rc;
  }

  LOG_INFO("Successfully added column '%s' to table '%s'", field_meta.name(), name());
  return RC::SUCCESS;
}

RC Table::alter_table_drop_column(const char *field_name)
{
  // 保存旧的 TableMeta 用于回滚
  TableMeta old_meta = table_meta_;

  // 1. 更新 TableMeta
  RC rc = table_meta_.drop_field(field_name);
  if (rc != RC::SUCCESS) {
    LOG_WARN("Failed to drop field from table meta");
    return rc;
  }

  // 2. 数据迁移：重新组织记录数据
  rc = migrate_data_for_drop_column(old_meta);
  if (rc != RC::SUCCESS) {
    LOG_WARN("Failed to migrate data for drop column");
    // 回滚元数据修改
    table_meta_ = old_meta;
    return rc;
  }

  // 3. 持久化元数据
  rc = sync();
  if (rc != RC::SUCCESS) {
    LOG_WARN("Failed to sync table meta after dropping column");
    return rc;
  }

  LOG_INFO("Successfully dropped column '%s' from table '%s'", field_name, name());
  return RC::SUCCESS;
}

RC Table::alter_table_rename_column(const char *old_name, const char *new_name)
{
  // 1. 更新 TableMeta
  RC rc = table_meta_.rename_field(old_name, new_name);
  if (rc != RC::SUCCESS) {
    LOG_WARN("Failed to rename field in table meta");
    return rc;
  }

  // 2. 重命名不需要数据迁移，只需要持久化元数据
  rc = sync();
  if (rc != RC::SUCCESS) {
    LOG_WARN("Failed to sync table meta after renaming column");
    return rc;
  }

  LOG_INFO("Successfully renamed column '%s' to '%s' in table '%s'", old_name, new_name, name());
  return RC::SUCCESS;
}

RC Table::alter_table_modify_column(const char *field_name, const FieldMeta &new_field_meta)
{
  // 保存旧的 TableMeta 用于回滚
  TableMeta old_meta = table_meta_;

  // 1. 更新 TableMeta
  RC rc = table_meta_.modify_field(field_name, new_field_meta);
  if (rc != RC::SUCCESS) {
    LOG_WARN("Failed to modify field in table meta");
    return rc;
  }

  // 2. 数据迁移：转换字段类型和长度
  rc = migrate_data_for_modify_column(old_meta, field_name);
  if (rc != RC::SUCCESS) {
    LOG_WARN("Failed to migrate data for modify column");
    // 回滚元数据修改
    table_meta_ = old_meta;
    return rc;
  }

  // 3. 持久化元数据
  rc = sync();
  if (rc != RC::SUCCESS) {
    LOG_WARN("Failed to sync table meta after modifying column");
    return rc;
  }

  LOG_INFO("Successfully modified column '%s' in table '%s'", field_name, name());
  return RC::SUCCESS;
}

// 数据迁移辅助方法

RC Table::migrate_data_for_add_column(const FieldMeta &new_field)
{
  // MiniOB 使用定长记录，每个页面的 record_size 是固定的
  // 因此 ADD COLUMN 需要重建数据文件：收集旧数据 -> 删除数据文件 -> 更新元数据 -> 重建数据文件 -> 插入新数据
  
  // 1. 保存旧的TableMeta信息
  TableMeta old_meta = table_meta_;
  
  // 2. 收集所有现有记录
  RecordScanner *scanner = nullptr;
  RC             rc      = get_record_scanner(scanner, nullptr, ReadWriteMode::READ_ONLY);
  if (rc != RC::SUCCESS) {
    LOG_WARN("Failed to get record scanner");
    return rc;
  }

  rc = scanner->open_scan();
  if (rc != RC::SUCCESS) {
    LOG_WARN("Failed to open scan");
    delete scanner;
    return rc;
  }

  // 收集所有现有记录的数据
  vector<char *> old_records;
  Record old_record;
  while (RC::SUCCESS == (rc = scanner->next(old_record))) {
    char *record_data = (char *)malloc(old_meta.record_size());
    if (record_data == nullptr) {
      LOG_WARN("Failed to allocate memory for old record");
      scanner->close_scan();
      delete scanner;
      // 清理已分配的内存
      for (char *data : old_records) {
        free(data);
      }
      return RC::NOMEM;
    }
    memcpy(record_data, old_record.data(), old_meta.record_size());
    old_records.push_back(record_data);
  }

  scanner->close_scan();
  delete scanner;

  if (rc != RC::RECORD_EOF) {
    LOG_WARN("Failed to scan records");
    // 清理已分配的内存
    for (char *data : old_records) {
      free(data);
    }
    return rc;
  }

  // 3. 更新元数据（添加新字段）
  rc = table_meta_.add_field(new_field);
  if (rc != RC::SUCCESS) {
    LOG_WARN("Failed to add field to table meta");
    // 清理已分配的内存
    for (char *data : old_records) {
      free(data);
    }
    return rc;
  }

  // 获取更新后的字段元数据（包含正确的offset）
  const FieldMeta *added_field = table_meta_.field(new_field.name());
  if (added_field == nullptr) {
    LOG_WARN("Failed to get added field meta");
    // 清理已分配的内存
    for (char *data : old_records) {
      free(data);
    }
    return RC::INTERNAL;
  }

  // 4. 关闭并重建数据文件
  rc = engine_->rebuild_data_file();
  if (rc != RC::SUCCESS) {
    LOG_WARN("Failed to rebuild data file");
    // 清理已分配的内存
    for (char *data : old_records) {
      free(data);
    }
    return rc;
  }

  // 5. 插入扩展后的记录
  int new_record_size = table_meta_.record_size();
  
  for (size_t i = 0; i < old_records.size(); i++) {
    // 创建新记录数据
    char *new_record_data = (char *)malloc(new_record_size);
    if (new_record_data == nullptr) {
      LOG_WARN("Failed to allocate memory for new record");
      // 清理已分配的内存
      for (char *data : old_records) {
        free(data);
      }
      return RC::NOMEM;
    }
    
    // 初始化整个记录为0
    memset(new_record_data, 0, new_record_size);
    
    // 按字段复制数据（使用新旧TableMeta的字段映射）
    for (int j = 0; j < table_meta_.field_num(); j++) {
      const FieldMeta *new_field_meta = table_meta_.field(j);
      const FieldMeta *old_field_meta = old_meta.field(new_field_meta->name());
      
      if (old_field_meta != nullptr) {
        // 字段在旧记录中存在，复制数据
        memcpy(new_record_data + new_field_meta->offset(), 
               old_records[i] + old_field_meta->offset(), 
               new_field_meta->len());
      }
      // 如果字段不存在（即新添加的字段），已经通过memset初始化为0
    }

    // 创建 Record 对象并插入
    Record new_record;
    new_record.set_data_owner(new_record_data, new_record_size);
    
    rc = insert_record(new_record);
    if (rc != RC::SUCCESS) {
      LOG_WARN("Failed to insert migrated record %zu", i);
      // 清理已分配的内存
      for (char *data : old_records) {
        free(data);
      }
      return rc;
    }
  }

  // 清理旧记录的内存
  for (char *data : old_records) {
    free(data);
  }

  LOG_INFO("Migrated %zu records for add column '%s', added %d bytes to each record", 
           old_records.size(), added_field->name(), added_field->len());
  return RC::SUCCESS;
}

RC Table::migrate_data_for_drop_column(const TableMeta &old_meta)
{
  // DROP COLUMN 需要重建数据文件，因为记录大小改变了
  // 策略：收集旧数据 -> 关闭并删除数据文件 -> 重新创建数据文件 -> 插入新数据
  
  // 1. 收集所有现有记录
  RecordScanner *scanner = nullptr;
  RC             rc      = get_record_scanner(scanner, nullptr, ReadWriteMode::READ_ONLY);
  if (rc != RC::SUCCESS) {
    LOG_WARN("Failed to get record scanner");
    return rc;
  }

  rc = scanner->open_scan();
  if (rc != RC::SUCCESS) {
    LOG_WARN("Failed to open scan");
    delete scanner;
    return rc;
  }

  // 收集所有现有记录的数据
  vector<char *> old_records;
  Record old_record;
  while (RC::SUCCESS == (rc = scanner->next(old_record))) {
    char *record_data = (char *)malloc(old_meta.record_size());
    if (record_data == nullptr) {
      LOG_WARN("Failed to allocate memory for old record");
      scanner->close_scan();
      delete scanner;
      // 清理已分配的内存
      for (char *data : old_records) {
        free(data);
      }
      return RC::NOMEM;
    }
    memcpy(record_data, old_record.data(), old_meta.record_size());
    old_records.push_back(record_data);
  }

  scanner->close_scan();
  delete scanner;

  if (rc != RC::RECORD_EOF) {
    LOG_WARN("Failed to scan records");
    // 清理已分配的内存
    for (char *data : old_records) {
      free(data);
    }
    return rc;
  }

  // 2. 关闭并重建数据文件
  rc = engine_->rebuild_data_file();
  if (rc != RC::SUCCESS) {
    LOG_WARN("Failed to rebuild data file");
    // 清理已分配的内存
    for (char *data : old_records) {
      free(data);
    }
    return rc;
  }

  // 3. 插入缩小后的记录
  int new_record_size = table_meta_.record_size();
  
  for (size_t i = 0; i < old_records.size(); i++) {
    // 创建新记录数据
    char *new_record_data = (char *)malloc(new_record_size);
    if (new_record_data == nullptr) {
      LOG_WARN("Failed to allocate memory for new record");
      // 清理已分配的内存
      for (char *data : old_records) {
        free(data);
      }
      return RC::NOMEM;
    }
    
    // 初始化整个记录为0
    memset(new_record_data, 0, new_record_size);
    
    // 按字段复制数据（使用新旧TableMeta的字段映射）
    for (int j = 0; j < table_meta_.field_num(); j++) {
      const FieldMeta *new_field_meta = table_meta_.field(j);
      const FieldMeta *old_field_meta = old_meta.field(new_field_meta->name());
      
      if (old_field_meta != nullptr) {
        // 字段在旧记录中存在，复制数据
        memcpy(new_record_data + new_field_meta->offset(), 
               old_records[i] + old_field_meta->offset(), 
               new_field_meta->len());
      }
    }

    // 创建 Record 对象并插入
    Record new_record;
    new_record.set_data_owner(new_record_data, new_record_size);
    
    rc = insert_record(new_record);
    if (rc != RC::SUCCESS) {
      LOG_WARN("Failed to insert migrated record %zu", i);
      // 清理已分配的内存
      for (char *data : old_records) {
        free(data);
      }
      return rc;
    }
  }

  // 清理旧记录的内存
  for (char *data : old_records) {
    free(data);
  }

  LOG_INFO("Migrated %zu records for drop column, new record size=%d", 
           old_records.size(), table_meta_.record_size());
  return RC::SUCCESS;
}

RC Table::migrate_data_for_modify_column(const TableMeta &old_meta, const char *field_name)
{
  // 获取记录扫描器
  RecordScanner *scanner = nullptr;
  RC             rc      = get_record_scanner(scanner, nullptr, ReadWriteMode::READ_WRITE);
  if (rc != RC::SUCCESS) {
    LOG_WARN("Failed to get record scanner");
    return rc;
  }

  rc = scanner->open_scan();
  if (rc != RC::SUCCESS) {
    LOG_WARN("Failed to open scan");
    delete scanner;
    return rc;
  }

  // 获取旧字段和新字段的元数据
  const FieldMeta *old_field = old_meta.field(field_name);
  const FieldMeta *new_field = table_meta_.field(field_name);

  if (old_field == nullptr || new_field == nullptr) {
    LOG_WARN("Field '%s' not found in old or new meta", field_name);
    scanner->close_scan();
    delete scanner;
    return RC::SCHEMA_FIELD_NOT_EXIST;
  }

  // 收集所有需要更新的记录
  vector<Record> records_to_update;
  Record         old_record;
  while (RC::SUCCESS == (rc = scanner->next(old_record))) {
    // 创建新记录，大小为新的 record_size
    Record new_record;
    rc = new_record.new_record(table_meta_.record_size());
    if (rc != RC::SUCCESS) {
      LOG_WARN("Failed to allocate new record");
      scanner->close_scan();
      delete scanner;
      return rc;
    }

    // 根据新的 TableMeta 重新组织数据
    for (int i = 0; i < table_meta_.field_num(); i++) {
      const FieldMeta *cur_new_field = table_meta_.field(i);
      const FieldMeta *cur_old_field = old_meta.field(cur_new_field->name());

      if (cur_old_field != nullptr) {
        if (strcmp(cur_new_field->name(), field_name) == 0) {
          // 这是被修改的字段，需要进行数据转换
          // 简化实现：如果新长度更大，复制旧数据并填充 0；如果更小，截断数据
          int copy_len = (old_field->len() < new_field->len()) ? old_field->len() : new_field->len();
          memcpy(new_record.data() + new_field->offset(), old_record.data() + old_field->offset(), copy_len);

          // 如果新长度更大，填充剩余部分为 0
          if (new_field->len() > old_field->len()) {
            memset(new_record.data() + new_field->offset() + copy_len, 0, new_field->len() - old_field->len());
          }
        } else {
          // 其他字段，直接复制
          memcpy(new_record.data() + cur_new_field->offset(), old_record.data() + cur_old_field->offset(),
              cur_new_field->len());
        }
      } else {
        // 字段不存在于旧记录中
        memset(new_record.data() + cur_new_field->offset(), 0, cur_new_field->len());
      }
    }

    // 保存 RID
    new_record.set_rid(old_record.rid());
    records_to_update.push_back(std::move(new_record));
  }

  scanner->close_scan();
  delete scanner;

  if (rc != RC::RECORD_EOF) {
    LOG_WARN("Failed to scan records");
    return rc;
  }

  // 使用 visit_record 更新每条记录
  for (Record &new_record : records_to_update) {
    rc = visit_record(new_record.rid(), [&new_record, this](Record &record) {
      // 更新记录数据
      memcpy(record.data(), new_record.data(), new_record.len());
      return true;  // 返回 true 表示需要更新
    });

    if (rc != RC::SUCCESS) {
      LOG_WARN("Failed to update record at rid=%s", new_record.rid().to_string().c_str());
      return rc;
    }
  }

  LOG_INFO("Migrated %d records for modify column '%s', old_len=%d, new_len=%d", records_to_update.size(), field_name,
      old_field->len(), new_field->len());
  return RC::SUCCESS;
}

