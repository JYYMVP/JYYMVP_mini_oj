-- ============================================================================
-- Mini OJ 完整数据库导出文件
-- ============================================================================
-- 
-- 导出时间: 2025-10-28
-- 数据库版本: MySQL 8.0.43
-- 字符集: utf8mb4
-- 
-- 本文件包含:
--   ✅ 14 个完整的表结构
--   ✅ 所有现有数据（包括用户、题目、提交记录等）
--   ✅ 2 个触发器（自动更新统计数据）
--   ✅ 外键约束和索引
-- 
-- 表清单:
--   1. roles               - 角色表（3条数据）
--   2. users               - 用户表（3条数据，包含管理员）
--   3. problems            - 题目表（3条数据）
--   4. contests            - 比赛表
--   5. contest_problems    - 比赛题目关联表
--   6. submissions         - 提交记录表（3条数据）
--   7. results             - 评测结果表（2条数据）
--   8. submission_testcases - 测试用例表（4条数据）
--   9. external_jobs       - 外部评测队列表（1条数据）
--   10. lab_honors         - 实验室荣誉表
--   11. lab_members        - 实验室成员表
--   12. problem_tags       - 题目标签表
--   13. user_solved_history - 用户解题历史表
--   14. user_activity_log  - 用户活动日志表（3条数据）
-- 
-- 使用方法:
--   mysql -uroot -p < mini_oj_schema_new.sql
-- 
-- 注意事项:
--   ⚠️  本文件会删除并重建 mini_oj 数据库
--   ⚠️  执行前请确保备份重要数据
--   ⚠️  需要 MySQL 8.0+ 版本
-- 
-- ============================================================================

-- MySQL dump 10.13  Distrib 8.0.43, for Linux (x86_64)
--
-- Host: localhost    Database: mini_oj
-- ------------------------------------------------------
-- Server version	8.0.43

/*!40101 SET @OLD_CHARACTER_SET_CLIENT=@@CHARACTER_SET_CLIENT */;
/*!40101 SET @OLD_CHARACTER_SET_RESULTS=@@CHARACTER_SET_RESULTS */;
/*!40101 SET @OLD_COLLATION_CONNECTION=@@COLLATION_CONNECTION */;
/*!50503 SET NAMES utf8mb4 */;
/*!40103 SET @OLD_TIME_ZONE=@@TIME_ZONE */;
/*!40103 SET TIME_ZONE='+00:00' */;
/*!40014 SET @OLD_UNIQUE_CHECKS=@@UNIQUE_CHECKS, UNIQUE_CHECKS=0 */;
/*!40014 SET @OLD_FOREIGN_KEY_CHECKS=@@FOREIGN_KEY_CHECKS, FOREIGN_KEY_CHECKS=0 */;
/*!40101 SET @OLD_SQL_MODE=@@SQL_MODE, SQL_MODE='NO_AUTO_VALUE_ON_ZERO' */;
/*!40111 SET @OLD_SQL_NOTES=@@SQL_NOTES, SQL_NOTES=0 */;

--
-- Current Database: `mini_oj`
--

CREATE DATABASE /*!32312 IF NOT EXISTS*/ `mini_oj` /*!40100 DEFAULT CHARACTER SET utf8mb4 COLLATE utf8mb4_general_ci */ /*!80016 DEFAULT ENCRYPTION='N' */;

USE `mini_oj`;

--
-- Table structure for table `contest_problems`
--

DROP TABLE IF EXISTS `contest_problems`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `contest_problems` (
  `id` bigint NOT NULL AUTO_INCREMENT,
  `contest_id` int NOT NULL,
  `problem_id` int NOT NULL,
  `problem_label` varchar(20) DEFAULT NULL,
  `points` int DEFAULT NULL,
  PRIMARY KEY (`id`),
  KEY `fk_cp_contest` (`contest_id`),
  KEY `fk_cp_problem` (`problem_id`),
  CONSTRAINT `fk_cp_contest` FOREIGN KEY (`contest_id`) REFERENCES `contests` (`id`) ON DELETE CASCADE,
  CONSTRAINT `fk_cp_problem` FOREIGN KEY (`problem_id`) REFERENCES `problems` (`id`) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `contest_problems`
--

LOCK TABLES `contest_problems` WRITE;
/*!40000 ALTER TABLE `contest_problems` DISABLE KEYS */;
/*!40000 ALTER TABLE `contest_problems` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `contests`
--

DROP TABLE IF EXISTS `contests`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `contests` (
  `id` int NOT NULL AUTO_INCREMENT,
  `title` varchar(255) NOT NULL,
  `short_name` varchar(100) DEFAULT NULL,
  `description` text,
  `start_time` datetime NOT NULL,
  `end_time` datetime NOT NULL,
  `is_public` tinyint(1) DEFAULT '1',
  `created_by` int DEFAULT NULL,
  `created_at` timestamp NULL DEFAULT CURRENT_TIMESTAMP,
  `updated_at` timestamp NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
  PRIMARY KEY (`id`),
  KEY `fk_contest_creator` (`created_by`),
  CONSTRAINT `fk_contest_creator` FOREIGN KEY (`created_by`) REFERENCES `users` (`id`) ON DELETE SET NULL
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `contests`
--

LOCK TABLES `contests` WRITE;
/*!40000 ALTER TABLE `contests` DISABLE KEYS */;
/*!40000 ALTER TABLE `contests` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `external_jobs`
--

DROP TABLE IF EXISTS `external_jobs`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `external_jobs` (
  `id` bigint NOT NULL AUTO_INCREMENT,
  `submission_id` bigint NOT NULL,
  `target` varchar(64) NOT NULL,
  `payload` json DEFAULT NULL,
  `status` enum('pending','claimed','done','failed') DEFAULT 'pending',
  `claimed_by` varchar(255) DEFAULT NULL,
  `result_json` json DEFAULT NULL,
  `created_at` timestamp NULL DEFAULT CURRENT_TIMESTAMP,
  `updated_at` timestamp NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
  PRIMARY KEY (`id`),
  KEY `submission_id` (`submission_id`),
  KEY `status` (`status`),
  CONSTRAINT `external_jobs_ibfk_1` FOREIGN KEY (`submission_id`) REFERENCES `submissions` (`id`) ON DELETE CASCADE
) ENGINE=InnoDB AUTO_INCREMENT=2 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `external_jobs`
--

LOCK TABLES `external_jobs` WRITE;
/*!40000 ALTER TABLE `external_jobs` DISABLE KEYS */;
INSERT INTO `external_jobs` (`id`, `submission_id`, `target`, `payload`, `status`, `claimed_by`, `result_json`, `created_at`, `updated_at`) VALUES (1,3,'codeforces','{\"code\": \"#include <iostream>\\nusing namespace std;\\nint main() {\\n    int n;\\n    cin >> n;\\n    for(int i = 0; i < n; i++) {\\n        cout << \\\"Yes\\\" << endl;\\n    }\\n    return 0;\\n}\", \"source\": \"codeforces\", \"user_id\": 5, \"language\": \"C++17\", \"problem_id\": 3, \"submission_id\": 3, \"source_problem_id\": \"1900A\"}','pending',NULL,NULL,'2025-10-27 06:58:53','2025-10-27 06:58:53');
/*!40000 ALTER TABLE `external_jobs` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `lab_honors`
--

DROP TABLE IF EXISTS `lab_honors`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `lab_honors` (
  `id` int NOT NULL AUTO_INCREMENT,
  `title` varchar(255) NOT NULL COMMENT '荣誉标题',
  `description` text COMMENT '荣誉详情',
  `honor_date` date NOT NULL COMMENT '获奖日期',
  `honor_type` enum('team','individual','lab') DEFAULT 'team' COMMENT '荣誉类型',
  `level` enum('international','national','provincial','school') DEFAULT 'school' COMMENT '级别',
  `image_url` varchar(512) DEFAULT NULL COMMENT '图片链接',
  `created_at` timestamp NULL DEFAULT CURRENT_TIMESTAMP,
  `created_by` int DEFAULT NULL,
  PRIMARY KEY (`id`),
  KEY `idx_honor_date` (`honor_date` DESC),
  KEY `created_by` (`created_by`),
  CONSTRAINT `lab_honors_ibfk_1` FOREIGN KEY (`created_by`) REFERENCES `users` (`id`) ON DELETE SET NULL
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci COMMENT='实验室荣誉表';
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `lab_honors`
--

LOCK TABLES `lab_honors` WRITE;
/*!40000 ALTER TABLE `lab_honors` DISABLE KEYS */;
/*!40000 ALTER TABLE `lab_honors` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `lab_members`
--

DROP TABLE IF EXISTS `lab_members`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `lab_members` (
  `id` int NOT NULL AUTO_INCREMENT,
  `user_id` int DEFAULT NULL COMMENT '关联用户ID（可选）',
  `name` varchar(100) NOT NULL COMMENT '姓名',
  `student_id` varchar(50) DEFAULT NULL COMMENT '学号',
  `grade` int DEFAULT NULL COMMENT '年级',
  `major` varchar(100) DEFAULT NULL COMMENT '专业',
  `role` enum('professor','graduate','undergraduate','alumni') DEFAULT 'undergraduate' COMMENT '角色',
  `avatar_url` varchar(512) DEFAULT NULL COMMENT '头像',
  `bio` text COMMENT '个人简介',
  `cf_handle` varchar(100) DEFAULT NULL COMMENT 'CF账号',
  `github_url` varchar(255) DEFAULT NULL COMMENT 'GitHub链接',
  `email` varchar(100) DEFAULT NULL COMMENT '邮箱',
  `join_date` date DEFAULT NULL COMMENT '加入日期',
  `is_active` tinyint(1) DEFAULT '1' COMMENT '是否在读',
  `display_order` int DEFAULT '0' COMMENT '显示顺序',
  `created_at` timestamp NULL DEFAULT CURRENT_TIMESTAMP,
  `updated_at` timestamp NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
  PRIMARY KEY (`id`),
  UNIQUE KEY `user_id` (`user_id`),
  KEY `idx_role_order` (`role`,`display_order`),
  KEY `idx_cf_handle` (`cf_handle`),
  CONSTRAINT `lab_members_ibfk_1` FOREIGN KEY (`user_id`) REFERENCES `users` (`id`) ON DELETE SET NULL
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci COMMENT='实验室成员表';
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `lab_members`
--

LOCK TABLES `lab_members` WRITE;
/*!40000 ALTER TABLE `lab_members` DISABLE KEYS */;
/*!40000 ALTER TABLE `lab_members` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `problem_tags`
--

DROP TABLE IF EXISTS `problem_tags`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `problem_tags` (
  `id` int NOT NULL AUTO_INCREMENT,
  `problem_id` int NOT NULL,
  `tag` varchar(100) NOT NULL,
  `created_at` timestamp NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`id`),
  KEY `fk_pt_pid` (`problem_id`),
  CONSTRAINT `fk_pt_pid` FOREIGN KEY (`problem_id`) REFERENCES `problems` (`id`) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `problem_tags`
--

LOCK TABLES `problem_tags` WRITE;
/*!40000 ALTER TABLE `problem_tags` DISABLE KEYS */;
/*!40000 ALTER TABLE `problem_tags` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `problems`
--

DROP TABLE IF EXISTS `problems`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `problems` (
  `id` int NOT NULL AUTO_INCREMENT,
  `title` varchar(255) NOT NULL,
  `slug` varchar(255) DEFAULT NULL,
  `description` longtext NOT NULL,
  `input_format` text,
  `output_format` text,
  `sample_input` text,
  `sample_output` text,
  `time_limit` int NOT NULL DEFAULT '1000',
  `memory_limit` int NOT NULL DEFAULT '65536',
  `difficulty` enum('easy','medium','hard') DEFAULT 'medium',
  `score` int DEFAULT '100',
  `is_spj` tinyint(1) DEFAULT '0',
  `spj_program` text,
  `source` varchar(100) DEFAULT 'local',
  `source_problem_id` varchar(128) DEFAULT NULL,
  `total_submissions` int DEFAULT '0',
  `total_accepted` int DEFAULT '0',
  `created_by` int DEFAULT NULL,
  `created_at` timestamp NULL DEFAULT CURRENT_TIMESTAMP,
  `updated_at` timestamp NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
  PRIMARY KEY (`id`),
  KEY `fk_problems_creator` (`created_by`),
  KEY `idx_problems_difficulty` (`difficulty`),
  KEY `idx_problems_source` (`source`),
  KEY `idx_problems_slug` (`slug`),
  CONSTRAINT `fk_problems_creator` FOREIGN KEY (`created_by`) REFERENCES `users` (`id`) ON DELETE SET NULL
) ENGINE=InnoDB AUTO_INCREMENT=4 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `problems`
--

LOCK TABLES `problems` WRITE;
/*!40000 ALTER TABLE `problems` DISABLE KEYS */;
INSERT INTO `problems` (`id`, `title`, `slug`, `description`, `input_format`, `output_format`, `sample_input`, `sample_output`, `time_limit`, `memory_limit`, `difficulty`, `score`, `is_spj`, `spj_program`, `source`, `source_problem_id`, `total_submissions`, `total_accepted`, `created_by`, `created_at`, `updated_at`) VALUES (1,'A+B Problem',NULL,'计算两个整数的和','两个整数a和b','a+b的结果','1 2','3',1000,65536,'easy',100,0,NULL,'local',NULL,2,0,NULL,'2025-10-26 06:10:26','2025-10-26 07:30:42'),(2,'斐波那契数列',NULL,'计算第n个斐波那契数','一个整数n','第n个斐波那契数','5','5',1000,65536,'medium',100,0,NULL,'local',NULL,0,0,NULL,'2025-10-26 06:10:26','2025-10-26 06:10:26'),(3,'CF 1900A',NULL,'Imported from CF',NULL,NULL,NULL,NULL,1000,65536,'medium',100,0,NULL,'codeforces','1900A',1,0,5,'2025-10-26 06:29:43','2025-10-27 06:58:52');
/*!40000 ALTER TABLE `problems` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `results`
--

DROP TABLE IF EXISTS `results`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `results` (
  `submission_id` bigint NOT NULL,
  `details` longtext,
  `created_at` timestamp NULL DEFAULT CURRENT_TIMESTAMP,
  `updated_at` timestamp NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
  PRIMARY KEY (`submission_id`),
  CONSTRAINT `fk_res_submission` FOREIGN KEY (`submission_id`) REFERENCES `submissions` (`id`) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `results`
--

LOCK TABLES `results` WRITE;
/*!40000 ALTER TABLE `results` DISABLE KEYS */;
INSERT INTO `results` (`submission_id`, `details`, `created_at`, `updated_at`) VALUES (1,'Test sample1: AC (12ms)\nTest sample2: AC (7ms)\nTest sample3: SE (7ms)\n','2025-10-26 07:29:22','2025-10-26 07:29:22'),(2,'Test sample1: AC (10ms)\nTest sample2: AC (7ms)\n','2025-10-26 07:30:43','2025-10-26 07:30:43');
/*!40000 ALTER TABLE `results` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `roles`
--

DROP TABLE IF EXISTS `roles`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `roles` (
  `id` int NOT NULL AUTO_INCREMENT,
  `name` varchar(50) NOT NULL,
  `description` varchar(255) DEFAULT NULL,
  PRIMARY KEY (`id`),
  UNIQUE KEY `name` (`name`)
) ENGINE=InnoDB AUTO_INCREMENT=4 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `roles`
--

LOCK TABLES `roles` WRITE;
/*!40000 ALTER TABLE `roles` DISABLE KEYS */;
INSERT INTO `roles` (`id`, `name`, `description`) VALUES (1,'superadmin','具有赋予管理员权限的最高权限'),(2,'admin','管理员，能管理题目/比赛/用户'),(3,'user','普通用户');
/*!40000 ALTER TABLE `roles` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `submission_testcases`
--

DROP TABLE IF EXISTS `submission_testcases`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `submission_testcases` (
  `id` bigint NOT NULL AUTO_INCREMENT,
  `submission_id` bigint NOT NULL,
  `testcase_name` varchar(255) DEFAULT NULL,
  `result` enum('AC','WA','TLE','RE','OLE','PE') DEFAULT 'AC',
  `time_used` int DEFAULT '0',
  `memory_used` int DEFAULT '0',
  `output` text,
  `created_at` timestamp NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`id`),
  KEY `fk_st_submission` (`submission_id`),
  CONSTRAINT `fk_st_submission` FOREIGN KEY (`submission_id`) REFERENCES `submissions` (`id`) ON DELETE CASCADE
) ENGINE=InnoDB AUTO_INCREMENT=5 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `submission_testcases`
--

LOCK TABLES `submission_testcases` WRITE;
/*!40000 ALTER TABLE `submission_testcases` DISABLE KEYS */;
INSERT INTO `submission_testcases` (`id`, `submission_id`, `testcase_name`, `result`, `time_used`, `memory_used`, `output`, `created_at`) VALUES (1,1,'sample1','AC',12,0,NULL,'2025-10-26 07:29:22'),(2,1,'sample2','AC',7,0,NULL,'2025-10-26 07:29:22'),(3,2,'sample1','AC',10,0,NULL,'2025-10-26 07:30:43'),(4,2,'sample2','AC',7,0,NULL,'2025-10-26 07:30:43');
/*!40000 ALTER TABLE `submission_testcases` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `submissions`
--

DROP TABLE IF EXISTS `submissions`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `submissions` (
  `id` bigint NOT NULL AUTO_INCREMENT,
  `user_id` int NOT NULL,
  `problem_id` int NOT NULL,
  `contest_id` int DEFAULT NULL,
  `language` varchar(50) NOT NULL,
  `code` longtext NOT NULL,
  `code_hash` varchar(128) DEFAULT NULL,
  `compile_output` longtext,
  `status` enum('queued','compiling','running','done','pending_remote') DEFAULT 'queued',
  `result` enum('AC','WA','TLE','MLE','RE','CE','SE') DEFAULT NULL,
  `time_used` int DEFAULT '0',
  `memory_used` int DEFAULT '0',
  `judge_host` varchar(128) DEFAULT NULL,
  `created_at` timestamp NULL DEFAULT CURRENT_TIMESTAMP,
  `updated_at` timestamp NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
  PRIMARY KEY (`id`),
  KEY `fk_sub_user` (`user_id`),
  KEY `fk_sub_problem` (`problem_id`),
  KEY `fk_sub_contest` (`contest_id`),
  CONSTRAINT `fk_sub_contest` FOREIGN KEY (`contest_id`) REFERENCES `contests` (`id`) ON DELETE SET NULL,
  CONSTRAINT `fk_sub_problem` FOREIGN KEY (`problem_id`) REFERENCES `problems` (`id`) ON DELETE CASCADE,
  CONSTRAINT `fk_sub_user` FOREIGN KEY (`user_id`) REFERENCES `users` (`id`) ON DELETE CASCADE
) ENGINE=InnoDB AUTO_INCREMENT=4 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `submissions`
--

LOCK TABLES `submissions` WRITE;
/*!40000 ALTER TABLE `submissions` DISABLE KEYS */;
INSERT INTO `submissions` (`id`, `user_id`, `problem_id`, `contest_id`, `language`, `code`, `code_hash`, `compile_output`, `status`, `result`, `time_used`, `memory_used`, `judge_host`, `created_at`, `updated_at`) VALUES (1,2,1,NULL,'C++','#include <iostream>\nusing namespace std;\nint main() { int a, b; cin >> a >> b; cout << a + b << endl; return 0; }',NULL,NULL,'running',NULL,0,0,NULL,'2025-10-26 07:29:21','2025-10-26 07:29:21'),(2,2,1,NULL,'C++','#include <iostream>\nusing namespace std;\nint main() { int a, b; cin >> a >> b; cout << a + b << endl; return 0; }',NULL,NULL,'running',NULL,0,0,NULL,'2025-10-26 07:30:42','2025-10-26 07:30:42'),(3,5,3,NULL,'C++17','#include <iostream>\nusing namespace std;\nint main() {\n    int n;\n    cin >> n;\n    for(int i = 0; i < n; i++) {\n        cout << \"Yes\" << endl;\n    }\n    return 0;\n}',NULL,NULL,'pending_remote',NULL,0,0,NULL,'2025-10-27 06:58:52','2025-10-27 06:58:53');
/*!40000 ALTER TABLE `submissions` ENABLE KEYS */;
UNLOCK TABLES;
/*!50003 SET @saved_cs_client      = @@character_set_client */ ;
/*!50003 SET @saved_cs_results     = @@character_set_results */ ;
/*!50003 SET @saved_col_connection = @@collation_connection */ ;
/*!50003 SET character_set_client  = utf8mb4 */ ;
/*!50003 SET character_set_results = utf8mb4 */ ;
/*!50003 SET collation_connection  = utf8mb4_0900_ai_ci */ ;
/*!50003 SET @saved_sql_mode       = @@sql_mode */ ;
/*!50003 SET sql_mode              = 'ONLY_FULL_GROUP_BY,STRICT_TRANS_TABLES,NO_ZERO_IN_DATE,NO_ZERO_DATE,ERROR_FOR_DIVISION_BY_ZERO,NO_ENGINE_SUBSTITUTION' */ ;
DELIMITER ;;
/*!50003 CREATE*/ /*!50017 DEFINER=`root`@`localhost`*/ /*!50003 TRIGGER `trg_submissions_after_insert` AFTER INSERT ON `submissions` FOR EACH ROW BEGIN
    UPDATE users SET submission_count = submission_count + 1 WHERE id = NEW.user_id;
    UPDATE problems SET total_submissions = total_submissions + 1 WHERE id = NEW.problem_id;
END */;;
DELIMITER ;
/*!50003 SET sql_mode              = @saved_sql_mode */ ;
/*!50003 SET character_set_client  = @saved_cs_client */ ;
/*!50003 SET character_set_results = @saved_cs_results */ ;
/*!50003 SET collation_connection  = @saved_col_connection */ ;
/*!50003 SET @saved_cs_client      = @@character_set_client */ ;
/*!50003 SET @saved_cs_results     = @@character_set_results */ ;
/*!50003 SET @saved_col_connection = @@collation_connection */ ;
/*!50003 SET character_set_client  = utf8mb4 */ ;
/*!50003 SET character_set_results = utf8mb4 */ ;
/*!50003 SET collation_connection  = utf8mb4_0900_ai_ci */ ;
/*!50003 SET @saved_sql_mode       = @@sql_mode */ ;
/*!50003 SET sql_mode              = 'ONLY_FULL_GROUP_BY,STRICT_TRANS_TABLES,NO_ZERO_IN_DATE,NO_ZERO_DATE,ERROR_FOR_DIVISION_BY_ZERO,NO_ENGINE_SUBSTITUTION' */ ;
DELIMITER ;;
/*!50003 CREATE*/ /*!50017 DEFINER=`root`@`localhost`*/ /*!50003 TRIGGER `trg_submissions_after_update` AFTER UPDATE ON `submissions` FOR EACH ROW BEGIN
    IF ( (OLD.result IS NULL OR OLD.result <> 'AC') AND (NEW.result = 'AC') ) THEN
        INSERT INTO user_solved_history (user_id, problem_id, submission_id)
        SELECT NEW.user_id, NEW.problem_id, NEW.id
        FROM DUAL
        WHERE NOT EXISTS (
            SELECT 1 FROM user_solved_history WHERE user_id = NEW.user_id AND problem_id = NEW.problem_id
        );
        IF ROW_COUNT() > 0 THEN
            UPDATE users SET accepted_count = accepted_count + 1 WHERE id = NEW.user_id;
            UPDATE problems SET total_accepted = total_accepted + 1 WHERE id = NEW.problem_id;
        END IF;
    END IF;
END */;;
DELIMITER ;
/*!50003 SET sql_mode              = @saved_sql_mode */ ;
/*!50003 SET character_set_client  = @saved_cs_client */ ;
/*!50003 SET character_set_results = @saved_cs_results */ ;
/*!50003 SET collation_connection  = @saved_col_connection */ ;

--
-- Table structure for table `user_activity_log`
--

DROP TABLE IF EXISTS `user_activity_log`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `user_activity_log` (
  `id` bigint NOT NULL AUTO_INCREMENT,
  `user_id` int NOT NULL,
  `action` varchar(50) NOT NULL,
  `detail` text,
  `ip_address` varchar(45) DEFAULT NULL,
  `created_at` timestamp NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`id`),
  KEY `fk_act_user` (`user_id`),
  CONSTRAINT `fk_act_user` FOREIGN KEY (`user_id`) REFERENCES `users` (`id`) ON DELETE CASCADE
) ENGINE=InnoDB AUTO_INCREMENT=4 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `user_activity_log`
--

LOCK TABLES `user_activity_log` WRITE;
/*!40000 ALTER TABLE `user_activity_log` DISABLE KEYS */;
INSERT INTO `user_activity_log` (`id`, `user_id`, `action`, `detail`, `ip_address`, `created_at`) VALUES (1,2,'submit','Submitted problem 1',NULL,'2025-10-26 07:29:21'),(2,2,'submit','Submitted problem 1',NULL,'2025-10-26 07:30:42'),(3,5,'submit_external','Submitted remote problem 3',NULL,'2025-10-27 06:58:53');
/*!40000 ALTER TABLE `user_activity_log` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `user_solved_history`
--

DROP TABLE IF EXISTS `user_solved_history`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `user_solved_history` (
  `id` bigint NOT NULL AUTO_INCREMENT,
  `user_id` int NOT NULL,
  `problem_id` int NOT NULL,
  `submission_id` bigint NOT NULL,
  `solved_at` timestamp NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`id`),
  UNIQUE KEY `uq_user_problem` (`user_id`,`problem_id`),
  KEY `fk_ush_problem` (`problem_id`),
  KEY `fk_ush_submission` (`submission_id`),
  CONSTRAINT `fk_ush_problem` FOREIGN KEY (`problem_id`) REFERENCES `problems` (`id`) ON DELETE CASCADE,
  CONSTRAINT `fk_ush_submission` FOREIGN KEY (`submission_id`) REFERENCES `submissions` (`id`) ON DELETE CASCADE,
  CONSTRAINT `fk_ush_user` FOREIGN KEY (`user_id`) REFERENCES `users` (`id`) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `user_solved_history`
--

LOCK TABLES `user_solved_history` WRITE;
/*!40000 ALTER TABLE `user_solved_history` DISABLE KEYS */;
/*!40000 ALTER TABLE `user_solved_history` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `users`
--

DROP TABLE IF EXISTS `users`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `users` (
  `id` int NOT NULL AUTO_INCREMENT,
  `username` varchar(100) NOT NULL,
  `password` varchar(255) NOT NULL,
  `nickname` varchar(100) NOT NULL,
  `email` varchar(255) DEFAULT NULL,
  `avatar` varchar(255) DEFAULT NULL,
  `bio` text,
  `role_id` int NOT NULL DEFAULT '3',
  `token_version` int DEFAULT '0',
  `rating` int DEFAULT '1500',
  `accepted_count` int DEFAULT '0',
  `submission_count` int DEFAULT '0',
  `online_status` tinyint(1) DEFAULT '0',
  `last_login` timestamp NULL DEFAULT NULL,
  `cf_handle` varchar(64) DEFAULT NULL,
  `cf_rating` int DEFAULT NULL,
  `cf_max_rating` int DEFAULT NULL,
  `cf_rank` varchar(64) DEFAULT NULL,
  `cf_max_rank` varchar(64) DEFAULT NULL,
  `cf_avatar` varchar(255) DEFAULT NULL,
  `created_at` timestamp NULL DEFAULT CURRENT_TIMESTAMP,
  `updated_at` timestamp NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
  PRIMARY KEY (`id`),
  UNIQUE KEY `username` (`username`),
  UNIQUE KEY `nickname` (`nickname`),
  KEY `fk_users_role` (`role_id`),
  KEY `idx_users_email` (`email`),
  KEY `idx_users_nickname` (`nickname`),
  CONSTRAINT `fk_users_role` FOREIGN KEY (`role_id`) REFERENCES `roles` (`id`)
) ENGINE=InnoDB AUTO_INCREMENT=6 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `users`
--

LOCK TABLES `users` WRITE;
/*!40000 ALTER TABLE `users` DISABLE KEYS */;
INSERT INTO `users` (`id`, `username`, `password`, `nickname`, `email`, `avatar`, `bio`, `role_id`, `token_version`, `rating`, `accepted_count`, `submission_count`, `online_status`, `last_login`, `cf_handle`, `cf_rating`, `cf_max_rating`, `cf_rank`, `cf_max_rank`, `cf_avatar`, `created_at`, `updated_at`) VALUES (2,'alice','100000$sSFP2c44v_mCR0e_alyAwA$y8mFEopnaEtSH7hiix_X3E8oOeqf-F9Thiysm5bgtW4','Alice','',NULL,NULL,3,0,1500,0,4,0,NULL,'tourist',3629,4009,'legendary grandmaster',NULL,'https://userpic.codeforces.org/422/title/50a270ed4a722867.jpg','2025-10-26 06:14:47','2025-10-26 07:30:43'),(3,'testuser123','100000$viaI7bee3Vm5qn4Bjmto3w$liFGEYEg9tpwp10HDVB0ZfU9QxHla8tTdgxe95cdvgY','TestUser','test@example.com',NULL,NULL,3,0,1500,0,0,0,NULL,NULL,NULL,NULL,NULL,NULL,NULL,'2025-10-26 06:21:51','2025-10-26 06:21:51'),(5,'admin','100000$15-KFYzyGwI8Pdligu83KA$3fS4yTcADmll4XO97KrwMX7SZ10Kg77VGzf7FeWqnC4','管理员','admin@example.com',NULL,NULL,2,0,1500,0,1,0,NULL,'tourist',NULL,NULL,NULL,NULL,NULL,'2025-10-26 06:25:44','2025-10-27 08:17:12');
/*!40000 ALTER TABLE `users` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Dumping routines for database 'mini_oj'
--
/*!40103 SET TIME_ZONE=@OLD_TIME_ZONE */;

/*!40101 SET SQL_MODE=@OLD_SQL_MODE */;
/*!40014 SET FOREIGN_KEY_CHECKS=@OLD_FOREIGN_KEY_CHECKS */;
/*!40014 SET UNIQUE_CHECKS=@OLD_UNIQUE_CHECKS */;
/*!40101 SET CHARACTER_SET_CLIENT=@OLD_CHARACTER_SET_CLIENT */;
/*!40101 SET CHARACTER_SET_RESULTS=@OLD_CHARACTER_SET_RESULTS */;
/*!40101 SET COLLATION_CONNECTION=@OLD_COLLATION_CONNECTION */;
/*!40111 SET SQL_NOTES=@OLD_SQL_NOTES */;

-- Dump completed on 2025-10-28  0:39:15
