export interface User {
  id: number;
  username: string;
  nickname: string;
  role: string;
  email?: string;
  cf_handle?: string;
  cf_rating?: number;
  accepted_count?: number;
  submission_count?: number;
}

export interface Problem {
  id: number;
  title: string;
  difficulty: string;
  total_submissions: number;
  total_accepted: number;
  source: string;
  source_problem_id?: string;
}

export interface ProblemDetail extends Problem {
  description: string;
  input_format: string;
  output_format: string;
  sample_input: string;
  sample_output: string;
  time_limit: number;
  memory_limit: number;
  cf_submit_url?: string;
  user_cf_bound?: boolean;
  user_cf_handle?: string;
  require_login?: boolean;
}

export interface Submission {
  id: number;
  problem_id: number;
  language: string;
  status: string;
  result?: string;
  time_used?: number;
  memory_used?: number;
  created_at: string;
}

export interface Contest {
  id: number;
  title: string;
  short_name: string;
  description?: string;
  start_time: string;
  end_time: string;
  is_public: boolean;
  problems?: ContestProblem[];
}

export interface ContestProblem {
  label: string;
  id: number;
  title: string;
  source: string;
  source_problem_id?: string;
  points: number;
}

export interface ContestRank {
  user_id: number;
  username: string;
  nickname: string;
  solved: number;
  total_time: number;
}

export interface LabHonor {
  id: number;
  title: string;
  description: string;
  honor_date: string;
  honor_type: 'team' | 'individual' | 'lab';
  level: 'international' | 'national' | 'provincial' | 'school';
  image_url?: string;
}

export interface LabMember {
  id: number;
  name: string;
  student_id?: string;
  grade?: number;
  major?: string;
  role: 'professor' | 'graduate' | 'undergraduate' | 'alumni';
  avatar_url?: string;
  bio?: string;
  cf_handle?: string;
  github_url?: string;
  email?: string;
  join_date?: string;
  is_active: boolean;
}

export interface LabMemberCFRank {
  id: number;
  name: string;
  cf_handle: string;
  avatar_url?: string;
  rating: number;
  max_rating: number;
  rank: string;
}

