#ifndef DB_H
#define DB_H

/*
 * db.h —— 数据层
 * 用最朴素的“全局数组 + 文本文件”保存数据：
 *   data/db.txt 每行一条记录，用 Tab 分隔，程序启动时读入内存，改动后整体写回。
 * 初学者只要会看 struct 和数组，就能看懂全部数据。
 */

#define MAX_CLASSES   20
#define MAX_COURSES   50
#define MAX_STUDENTS  300
#define MAX_SCORES    3000
#define MAX_ANNOUNCES 30

#define DB_FILE "data/db.txt"

/* 班级，例如：物联263 */
typedef struct {
    int  id;
    char code[32];  /* 班级代号，课程、学生都用它关联 */
    char name[48];  /* 展示名称 */
} ClassInfo;

/* 课程 */
typedef struct {
    int  id;
    char name[64];
    char class_code[32];
    double credit;          /* 学分 */
    int  dimension;         /* 六维能力：0编程 1算法 2硬件 3网络 4系统 5创新 */
    int  published;         /* 0=草稿，1=已发布给学生 */
    char publish_time[24];
} Course;

/* 学生 */
typedef struct {
    int  id;
    char sid[32];       /* 学号 */
    char name[32];
    char class_code[32];
    char account[40];   /* 登录账号，默认等于学号 */
    char password[40];
} Student;

/* 一条成绩 = 课程 + 学号 */
typedef struct {
    int    course_id;
    char   sid[32];
    double score;
    int    published;
    char   updated[24];
    char   comment[160];    /* 曹老师给这位学生的简短评语 */
} Score;

/* 公告 */
typedef struct {
    int  id;
    char title[64];
    char content[512];
    char time[24];
} Announce;

/* 老师（本系统只有一位“曹老师”） */
typedef struct {
    char account[40];
    char password[40];
    char name[32];
} Teacher;

/* 所有数据都是全局的，api.c 直接读写，简单透明 */
extern Teacher   g_teacher;

extern ClassInfo g_classes[MAX_CLASSES];
extern int       g_class_count;

extern Course    g_courses[MAX_COURSES];
extern int       g_course_count;

extern Student   g_students[MAX_STUDENTS];
extern int       g_student_count;

extern Score     g_scores[MAX_SCORES];
extern int       g_score_count;

extern Announce  g_announces[MAX_ANNOUNCES];
extern int       g_announce_count;

/* 初始化：能读到 data/db.txt 就读，读不到就生成初始数据（曹老师 + 4 位学生） */
void db_init(void);

/* 把内存里的数据整体写回文件 */
int  db_save(void);

/* 数据版本号：任何修改都会 +1，前端靠它判断“要不要刷新” */
int  db_version(void);
void db_bump(void); /* 版本号 +1 并立即保存 */

/* 当前时间字符串，格式：2026-12-13 15:30 */
const char *now_str(char *buf, int cap);

/* 各类数据的下一个可用 id */
int db_next_class_id(void);
int db_next_course_id(void);
int db_next_student_id(void);
int db_next_announce_id(void);

/* 查找 */
Student *db_find_student_by_account(const char *account);
Student *db_find_student_by_sid(const char *sid);
Student *db_find_student_by_id(int id);
Course  *db_find_course(int id);
ClassInfo *db_find_class(const char *code);
Score   *db_find_score(int course_id, const char *sid);

#endif
