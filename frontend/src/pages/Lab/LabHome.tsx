import React, { useEffect, useState } from 'react';
import { Card, Typography, Timeline, Avatar, Row, Col, Divider, Tag, Empty, Spin } from 'antd';
import { TrophyOutlined, UserOutlined, GithubOutlined } from '@ant-design/icons';
import { labHonorAPI, labMemberAPI } from '../../api';
import { LabHonor, LabMember, LabMemberCFRank } from '../../types';
import './LabHome.css';

const { Title, Paragraph, Text } = Typography;

const LabHome: React.FC = () => {
  const [honors, setHonors] = useState<LabHonor[]>([]);
  const [members, setMembers] = useState<LabMember[]>([]);
  const [cfRanking, setCfRanking] = useState<LabMemberCFRank[]>([]);
  const [loading, setLoading] = useState(true);

  useEffect(() => {
    loadData();
  }, []);

  const loadData = async () => {
    setLoading(true);
    try {
      const [honorsRes, membersRes, cfRes] = await Promise.all([
        labHonorAPI.list(),
        labMemberAPI.list(),
        labMemberAPI.cfRanking()
      ]);
      setHonors(honorsRes.data);
      setMembers(membersRes.data.filter((m: LabMember) => m.is_active));
      setCfRanking(cfRes.data);
    } catch (error) {
      console.error('Failed to load lab data:', error);
    } finally {
      setLoading(false);
    }
  };

  const getLevelColor = (level: string) => {
    const colors: Record<string, string> = {
      international: 'red',
      national: 'orange',
      provincial: 'blue',
      school: 'green'
    };
    return colors[level] || 'default';
  };

  const getLevelText = (level: string) => {
    const texts: Record<string, string> = {
      international: '国际级',
      national: '国家级',
      provincial: '省级',
      school: '校级'
    };
    return texts[level] || level;
  };

  const getRoleText = (role: string) => {
    const texts: Record<string, string> = {
      professor: '教授',
      graduate: '研究生',
      undergraduate: '本科生',
      alumni: '校友'
    };
    return texts[role] || role;
  };

  const getRatingColor = (rating: number) => {
    if (rating >= 3000) return '#ff0000'; // legendary grandmaster
    if (rating >= 2400) return '#ff8c00'; // grandmaster
    if (rating >= 2100) return '#aa00aa'; // master
    if (rating >= 1900) return '#ff6600'; // candidate master
    if (rating >= 1600) return '#0000ff'; // expert
    if (rating >= 1400) return '#03a89e'; // specialist
    if (rating >= 1200) return '#008000'; // pupil
    return '#808080'; // newbie
  };

  if (loading) {
    return (
      <div style={{ textAlign: 'center', padding: '100px 0' }}>
        <Spin size="large" />
      </div>
    );
  }

  return (
    <div className="lab-home">
      {/* 实验室简介 */}
      <Card className="intro-card">
        <Title level={2}>
          <TrophyOutlined /> 实验室简介
        </Title>
        <Paragraph style={{ fontSize: '16px', lineHeight: '1.8' }}>
          欢迎来到我们的算法竞赛实验室！我们致力于培养优秀的算法竞赛人才，
          在各类国内外竞赛中取得了优异的成绩。实验室成员积极参加 ACM-ICPC、
          CCPC、蓝桥杯等各类算法竞赛，不断提升编程和算法能力。
        </Paragraph>
        <Paragraph style={{ fontSize: '16px', lineHeight: '1.8' }}>
          我们的愿景是打造一个充满活力、互相学习、共同进步的算法竞赛平台，
          为热爱算法的同学提供学习和交流的机会。
        </Paragraph>
      </Card>

      {/* 竞赛荣誉时间线 */}
      <Card className="honors-card" style={{ marginTop: '24px' }}>
        <Title level={2}>
          <TrophyOutlined /> 竞赛荣誉
        </Title>
        {honors.length === 0 ? (
          <Empty description="暂无荣誉记录" />
        ) : (
          <Timeline mode="left" style={{ marginTop: '24px' }}>
            {honors.map((honor) => (
              <Timeline.Item
                key={honor.id}
                label={<Text strong>{honor.honor_date}</Text>}
                color={getLevelColor(honor.level)}
              >
                <Card size="small" hoverable className="honor-item">
                  <Row gutter={16} align="middle">
                    <Col flex="auto">
                      <Title level={4} style={{ marginBottom: '8px' }}>
                        {honor.title}
                      </Title>
                      <Paragraph style={{ marginBottom: '8px' }}>
                        {honor.description}
                      </Paragraph>
                      <Tag color={getLevelColor(honor.level)}>
                        {getLevelText(honor.level)}
                      </Tag>
                    </Col>
                    {honor.image_url && (
                      <Col>
                        <img
                          src={honor.image_url}
                          alt={honor.title}
                          style={{
                            width: '120px',
                            height: '120px',
                            objectFit: 'cover',
                            borderRadius: '8px'
                          }}
                        />
                      </Col>
                    )}
                  </Row>
                </Card>
              </Timeline.Item>
            ))}
          </Timeline>
        )}
      </Card>

      {/* 成员风采 */}
      <Card className="members-card" style={{ marginTop: '24px' }}>
        <Title level={2}>
          <UserOutlined /> 成员风采
        </Title>
        {members.length === 0 ? (
          <Empty description="暂无成员信息" />
        ) : (
          <Row gutter={[16, 16]} style={{ marginTop: '24px' }}>
            {members.map((member) => (
              <Col xs={24} sm={12} md={8} lg={6} key={member.id}>
                <Card
                  hoverable
                  className="member-card"
                  cover={
                    <div style={{ padding: '20px', textAlign: 'center' }}>
                      <Avatar
                        size={100}
                        src={member.avatar_url}
                        icon={<UserOutlined />}
                      />
                    </div>
                  }
                >
                  <Card.Meta
                    title={
                      <div style={{ textAlign: 'center' }}>
                        <div>{member.name}</div>
                        <Tag color="blue" style={{ marginTop: '8px' }}>
                          {getRoleText(member.role)}
                        </Tag>
                      </div>
                    }
                    description={
                      <div style={{ textAlign: 'center' }}>
                        {member.grade && (
                          <div>{member.grade} 级</div>
                        )}
                        {member.major && (
                          <div style={{ fontSize: '12px', color: '#666' }}>
                            {member.major}
                          </div>
                        )}
                        {member.cf_handle && (
                          <div style={{ marginTop: '8px' }}>
                            <a
                              href={`https://codeforces.com/profile/${member.cf_handle}`}
                              target="_blank"
                              rel="noopener noreferrer"
                            >
                              CF: {member.cf_handle}
                            </a>
                          </div>
                        )}
                        {member.github_url && (
                          <div style={{ marginTop: '4px' }}>
                            <a
                              href={member.github_url}
                              target="_blank"
                              rel="noopener noreferrer"
                            >
                              <GithubOutlined /> GitHub
                            </a>
                          </div>
                        )}
                      </div>
                    }
                  />
                </Card>
              </Col>
            ))}
          </Row>
        )}
      </Card>

      {/* 成员 CF 排行榜 */}
      <Card className="cf-ranking-card" style={{ marginTop: '24px' }}>
        <Title level={2}>
          <TrophyOutlined /> Codeforces 排行榜
        </Title>
        {cfRanking.length === 0 ? (
          <Empty description="暂无排行数据" />
        ) : (
          <div style={{ marginTop: '24px' }}>
            {cfRanking.map((member, index) => (
              <Card
                key={member.id}
                size="small"
                hoverable
                style={{ marginBottom: '12px' }}
              >
                <Row align="middle" gutter={16}>
                  <Col flex="40px">
                    <div
                      style={{
                        fontSize: '24px',
                        fontWeight: 'bold',
                        color: index < 3 ? '#faad14' : '#999'
                      }}
                    >
                      #{index + 1}
                    </div>
                  </Col>
                  <Col flex="60px">
                    <Avatar
                      size={50}
                      src={member.avatar_url}
                      icon={<UserOutlined />}
                    />
                  </Col>
                  <Col flex="auto">
                    <div>
                      <Text strong style={{ fontSize: '16px' }}>
                        {member.name}
                      </Text>
                    </div>
                    <div>
                      <a
                        href={`https://codeforces.com/profile/${member.cf_handle}`}
                        target="_blank"
                        rel="noopener noreferrer"
                      >
                        {member.cf_handle}
                      </a>
                    </div>
                  </Col>
                  <Col>
                    <div style={{ textAlign: 'right' }}>
                      <div
                        style={{
                          fontSize: '24px',
                          fontWeight: 'bold',
                          color: getRatingColor(member.rating)
                        }}
                      >
                        {member.rating}
                      </div>
                      <div style={{ fontSize: '12px', color: '#666' }}>
                        最高: {member.max_rating}
                      </div>
                    </div>
                  </Col>
                </Row>
              </Card>
            ))}
          </div>
        )}
      </Card>
    </div>
  );
};

export default LabHome;
