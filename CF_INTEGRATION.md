# Codeforces 集成功能说明

## 功能概述

本 OJ 系统实现了与 Codeforces 的智能集成，允许用户：
1. **查看 CF 题目**并获取直达提交链接
2. **前往 CF 手动提交**代码（绕过自动化限制）
3. **自动同步提交记录**到本地 OJ

---

## 工作流程

### 1. 用户查看 CF 题目

**API**: `GET /problem/:id`

**场景A - 未登录用户**：
```json
{
  "title": "CF 1900A",
  "source": "codeforces",
  "source_problem_id": "1900A",
  "cf_submit_url": "https://codeforces.com/contest/1900/problem/A",
  "user_cf_bound": false,
  "require_login": true
}
```
**前端行为**：提示"请先登录"

---

**场景B - 已登录但未绑定 CF**：
```json
{
  "title": "CF 1900A",
  "cf_submit_url": "https://codeforces.com/contest/1900/problem/A",
  "user_cf_bound": false
}
```
**前端行为**：显示按钮"绑定 Codeforces 账号"，引导用户前往 `/user/bind_cf`

---

**场景C - 已绑定 CF 账号**：
```json
{
  "title": "CF 1900A",
  "cf_submit_url": "https://codeforces.com/contest/1900/problem/A",
  "user_cf_bound": true,
  "user_cf_handle": "tourist"
}
```
**前端行为**：
- 显示按钮"前往 Codeforces 提交"（点击打开新标签页）
- 显示按钮"同步我的提交记录"

---

### 2. 绑定 Codeforces 账号

**API**: `POST /user/bind_cf`

**请求**：
```json
{
  "handle": "your_cf_handle"
}
```

**响应**：
```json
{
  "status": "ok",
  "handle": "your_cf_handle",
  "rating": 3000,
  "maxRating": 3500,
  "rank": "international grandmaster"
}
```

---

### 3. 用户前往 CF 提交代码

用户点击"前往 Codeforces 提交"按钮后：
1. 在新标签页打开 `https://codeforces.com/contest/1900/problem/A`
2. 用户在 CF 网站手动提交代码
3. CF 正常判题（无 Cloudflare 问题）

---

### 4. 同步提交记录

**API**: `POST /codeforces/sync_submissions`

**作用**：
- 自动从 CF API 获取用户最近 50 条提交
- 只同步本地 OJ 已导入的 CF 题目
- 避免重复同步（通过 CF submission ID 去重）

**响应**：
```json
{
  "status": "ok",
  "synced": 50,           // 检查了 50 条记录
  "new_submissions": 3    // 新同步了 3 条提交
}
```

**前端建议**：
- 用户手动点击"同步提交记录"按钮
- 或者定期自动调用（如每 5 分钟）

---

## 数据库设计

### submissions 表新增字段

同步的 CF 提交使用以下标识：
- `judge_host = 'codeforces'` - 表示来自 CF
- `code_hash = '{cf_submission_id}'` - 存储 CF 提交 ID（用于去重）
- `code = '[Synced from CF]'` - 不存储实际代码（CF 不提供）

---

## 前端实现建议

### 题目详情页

```javascript
// 获取题目详情
const problem = await api.get(`/problem/${id}`);

if (problem.source === 'codeforces') {
  // 检查用户是否绑定 CF
  if (!problem.user_cf_bound) {
    if (problem.require_login) {
      showMessage('请先登录');
    } else {
      showMessage('请先绑定 Codeforces 账号');
      showButton('立即绑定', () => navigateTo('/bind-cf'));
    }
  } else {
    // 已绑定，显示提交按钮
    showButton('前往 Codeforces 提交', () => {
      window.open(problem.cf_submit_url, '_blank');
    });
    showButton('同步我的提交记录', async () => {
      const result = await api.post('/codeforces/sync_submissions');
      showMessage(`同步成功！新增 ${result.new_submissions} 条提交`);
      refreshSubmissionList();
    });
  }
}
```

### 自动同步（可选）

```javascript
// 用户打开题目页后，如果已绑定 CF，5 秒后自动同步一次
if (problem.user_cf_bound) {
  setTimeout(async () => {
    await api.post('/codeforces/sync_submissions');
  }, 5000);
}
```

---

## API 列表

| 端点 | 方法 | 认证 | 功能 |
|------|------|------|------|
| `/problem/:id` | GET | 可选 | 获取题目详情（含 CF 提交链接） |
| `/user/bind_cf` | POST | 必需 | 绑定 Codeforces 账号 |
| `/codeforces/me` | GET | 必需 | 查看已绑定的 CF 信息 |
| `/codeforces/sync_submissions` | POST | 必需 | 同步 CF 提交记录到本地 |

---

## 优势

✅ **合法合规**：用户手动在 CF 提交，不违反服务条款
✅ **无 Cloudflare 问题**：用户使用真实浏览器访问 CF
✅ **自动记录**：通过 CF API 同步提交历史
✅ **统一展示**：本地 OJ 可以展示用户在 CF 的提交记录
✅ **稳定可靠**：不依赖 web 自动化，维护成本低

---

## 测试命令

```bash
cd /home/Jyy666/mini_oj
./test_cf_integration.sh
```

---

## 下一步建议

1. **前端开发**：
   - 题目详情页添加"前往 CF 提交"按钮
   - 个人中心添加"绑定 CF 账号"功能
   - 提交列表区分本地提交和 CF 提交

2. **后台服务**（可选）：
   - 创建定时任务，每小时自动同步所有已绑定用户的 CF 提交
   - 使用 cron 或 systemd timer

3. **数据展示**：
   - 用户个人页面展示 CF rating 和徽章
   - 题目页面展示"本地通过 X 人 / CF 通过 Y 人"

---

**生成时间**: 2025-10-27
**作者**: Claude Code
