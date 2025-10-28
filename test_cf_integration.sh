#!/bin/bash
# CF 集成功能测试脚本

API_BASE="http://localhost:8080"

echo "========== CF 集成功能测试 =========="
echo

# 1. 登录
echo "[1] 登录获取 token..."
LOGIN_RESPONSE=$(curl -s -X POST -H "Content-Type: application/json" \
  -d '{"username":"admin","password":"admin123"}' \
  $API_BASE/login)

TOKEN=$(echo $LOGIN_RESPONSE | python3 -c "import sys,json; print(json.load(sys.stdin).get('token',''))" 2>/dev/null)

if [ -z "$TOKEN" ]; then
    echo "❌ 登录失败"
    exit 1
fi
echo "✅ 登录成功"
echo

# 2. 查看 CF 题目（已登录）
echo "[2] 查看 CF 题目详情..."
PROBLEM_RESPONSE=$(curl -s -H "Authorization: Bearer $TOKEN" $API_BASE/problem/3)
echo "$PROBLEM_RESPONSE" | python3 -m json.tool 2>/dev/null | grep -E "title|cf_submit_url|user_cf_bound|user_cf_handle"
echo

# 3. 检查 CF 绑定状态
USER_CF_BOUND=$(echo "$PROBLEM_RESPONSE" | python3 -c "import sys,json; print(json.load(sys.stdin).get('user_cf_bound',False))" 2>/dev/null)

if [ "$USER_CF_BOUND" = "True" ]; then
    echo "✅ 用户已绑定 CF 账号"
    echo

    # 4. 同步 CF 提交记录
    echo "[3] 同步 CF 提交记录..."
    SYNC_RESPONSE=$(curl -s -X POST -H "Authorization: Bearer $TOKEN" \
      -H "Content-Type: application/json" \
      $API_BASE/codeforces/sync_submissions)

    echo "$SYNC_RESPONSE" | python3 -m json.tool 2>/dev/null
    echo

    # 5. 查看同步的提交
    echo "[4] 查看提交记录..."
    curl -s -H "Authorization: Bearer $TOKEN" "$API_BASE/submissions?limit=5" | python3 -m json.tool 2>/dev/null | head -30
else
    echo "⚠️  用户未绑定 CF 账号"
    echo "提示：需要先调用 POST /user/bind_cf 绑定 CF 账号"
fi

echo
echo "========== 测试完成 =========="
