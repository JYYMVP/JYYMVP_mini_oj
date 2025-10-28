# Mini OJ 数据库迁移指南

## 📦 导出文件

**文件名**: `mini_oj_schema.sql` (28KB)

## ✅ 包含内容

### 数据库结构 (14个表)
1. ✅ roles - 角色表
2. ✅ users - 用户表
3. ✅ problems - 题目表
4. ✅ contests - 比赛表
5. ✅ contest_problems - 比赛题目关联
6. ✅ submissions - 提交记录
7. ✅ results - 评测结果
8. ✅ submission_testcases - 测试用例
9. ✅ external_jobs - 外部评测队列
10. ✅ lab_honors - 实验室荣誉 ⭐
11. ✅ lab_members - 实验室成员 ⭐
12. ✅ problem_tags - 题目标签
13. ✅ user_solved_history - 解题历史
14. ✅ user_activity_log - 活动日志

### 现有数据
- **用户数据** (3条): admin (管理员), alice, testuser123
- **题目数据** (3条): A+B Problem, 斐波那契, CF 1900A
- **提交记录** (3条)
- **评测结果** (2条)
- **角色数据** (3条): superadmin, admin, user

### 触发器
- ✅ trg_submissions_after_insert - 自动更新提交统计
- ✅ trg_submissions_after_update - 自动更新AC统计

## 🚀 使用方法

### 方法1：命令行导入（推荐）
```bash
# 在新服务器上执行
mysql -uroot -p < mini_oj_schema.sql
```

### 方法2：指定数据库
```bash
mysql -uroot -p mini_oj < mini_oj_schema.sql
```

### 方法3：MySQL客户端内导入
```sql
SOURCE /path/to/mini_oj_schema.sql;
```

## 👤 默认账号信息

### 管理员账号
- **用户名**: admin
- **昵称**: 管理员
- **角色**: admin (role_id: 2)
- **密码**: 需要重置（当前为 PBKDF2 加密）

### 测试用户
1. **alice** (普通用户，已绑定CF账号: tourist)
2. **testuser123** (普通用户)

## ⚠️ 注意事项

1. **数据库会被重建**
   - SQL文件开头有 `DROP DATABASE IF EXISTS mini_oj`
   - 执行前请确保备份重要数据

2. **MySQL版本要求**
   - 需要 MySQL 8.0+
   - 使用了 JSON 类型和新特性

3. **字符集**
   - 数据库字符集: utf8mb4
   - 排序规则: utf8mb4_general_ci

4. **外键约束**
   - 文件包含完整的外键约束
   - 导入时会自动建立关联

## 🔍 验证导入

导入后可以执行以下命令验证：

```sql
USE mini_oj;

-- 检查表数量
SELECT COUNT(*) FROM information_schema.tables
WHERE table_schema = 'mini_oj';
-- 应该返回: 14

-- 检查用户数据
SELECT username, nickname, role_id FROM users;
-- 应该有 3 个用户

-- 检查触发器
SHOW TRIGGERS;
-- 应该有 2 个触发器
```

## 📝 迁移后操作

1. **更新配置文件**
   ```bash
   vim src/config.h
   # 更新数据库密码和连接信息
   ```

2. **编译后端**
   ```bash
   cmake -B build -S .
   cmake --build build
   ```

3. **测试连接**
   ```bash
   ./bin/api_server  # 启动API服务器
   ./bin/judge_worker # 启动评测工作进程
   ```

## 🎉 完成

数据库迁移完成！所有表结构、数据、触发器已成功导出。
