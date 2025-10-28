import apiClient from './client';

// ==================== 认证 API ====================
export const authAPI = {
  // 登录
  login: (username: string, password: string) =>
    apiClient.post('/login', { username, password }),

  // 注册
  register: (data: { username: string; password: string; nickname: string; email?: string }) =>
    apiClient.post('/register', data),

  // 获取当前用户信息
  me: () => apiClient.get('/me'),
};

// ==================== 题目 API ====================
export const problemAPI = {
  // 获取题目列表
  list: () => apiClient.get('/problems'),

  // 获取题目详情
  detail: (id: number) => apiClient.get(`/problem/${id}`),
};

// ==================== 提交 API ====================
export const submissionAPI = {
  // 提交代码
  submit: (data: { problem_id: number; language: string; code: string }) =>
    apiClient.post('/submit', data),

  // 获取我的提交列表
  mySubmissions: (params?: { limit?: number }) =>
    apiClient.get('/submissions', { params }),

  // 获取提交结果
  result: (id: number) => apiClient.get(`/result/${id}`),
};

// ==================== Codeforces API ====================
export const codeforcesAPI = {
  // 绑定 CF 账号
  bind: (handle: string) =>
    apiClient.post('/user/bind_cf', { handle }),

  // 获取我的 CF 信息
  me: () => apiClient.get('/codeforces/me'),

  // 同步 CF 提交记录
  syncSubmissions: () =>
    apiClient.post('/codeforces/sync_submissions'),

  // 导入 CF 题目（管理员）
  importProblem: (contest_id: string, index: string) =>
    apiClient.post('/codeforces/import_problem', { contest_id, index }),
};

// ==================== 管理员 API ====================
export const adminAPI = {
  // 添加题目
  addProblem: (data: any) =>
    apiClient.post('/admin/problem/add', data),
};

// ==================== 比赛 API ====================
export const contestAPI = {
  // 获取比赛列表
  list: () => apiClient.get('/contests'),

  // 获取比赛详情
  detail: (id: number) => apiClient.get(`/contest/${id}`),

  // 获取比赛排行榜
  ranklist: (id: number) => apiClient.get(`/contest/${id}/ranklist`),

  // 创建比赛（管理员）
  create: (data: {
    title: string;
    short_name?: string;
    description?: string;
    start_time: string;
    end_time: string;
    is_public?: number;
  }) => apiClient.post('/admin/contest/create', data),

  // 添加题目到比赛（管理员）
  addProblem: (contestId: number, data: {
    problem_id: number;
    problem_label: string;
    points?: number;
  }) => apiClient.post(`/admin/contest/${contestId}/add_problem`, data),
};

// ==================== 实验室荣誉 API ====================
export const labHonorAPI = {
  // 获取荣誉列表
  list: () => apiClient.get('/lab/honors'),

  // 添加荣誉（管理员）
  add: (data: {
    title: string;
    description?: string;
    honor_date: string;
    honor_type?: 'team' | 'individual' | 'lab';
    level?: 'international' | 'national' | 'provincial' | 'school';
    image_url?: string;
  }) => apiClient.post('/admin/lab/honor/add', data),

  // 更新荣誉（管理员）
  update: (id: number, data: any) =>
    apiClient.put(`/admin/lab/honor/${id}`, data),

  // 删除荣誉（管理员）
  delete: (id: number) =>
    apiClient.delete(`/admin/lab/honor/${id}`),
};

// ==================== 实验室成员 API ====================
export const labMemberAPI = {
  // 获取成员列表
  list: (params?: { role?: string }) =>
    apiClient.get('/lab/members', { params }),

  // 获取成员 CF 排行榜
  cfRanking: () => apiClient.get('/lab/members/cf_ranking'),

  // 添加成员（管理员）
  add: (data: {
    name: string;
    student_id?: string;
    grade?: number;
    major?: string;
    role?: 'professor' | 'graduate' | 'undergraduate' | 'alumni';
    avatar_url?: string;
    bio?: string;
    cf_handle?: string;
    github_url?: string;
    email?: string;
    join_date?: string;
    display_order?: number;
  }) => apiClient.post('/admin/lab/member/add', data),

  // 更新成员（管理员）
  update: (id: number, data: any) =>
    apiClient.put(`/admin/lab/member/${id}`, data),

  // 删除成员（管理员）
  delete: (id: number) =>
    apiClient.delete(`/admin/lab/member/${id}`),
};
