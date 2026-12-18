#ifdef _MSC_VER
#define _CRT_SECURE_NO_WARNINGS
#endif

#include "db.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
  #include <direct.h>
  #define MAKE_DIR(p) _mkdir(p)
#else
  #include <sys/stat.h>
  #define MAKE_DIR(p) mkdir(p, 0755)
#endif

Teacher   g_teacher;

ClassInfo g_classes[MAX_CLASSES];
int       g_class_count = 0;

Course    g_courses[MAX_COURSES];
int       g_course_count = 0;

Student   g_students[MAX_STUDENTS];
int       g_student_count = 0;

Score     g_scores[MAX_SCORES];
int       g_score_count = 0;

Announce  g_announces[MAX_ANNOUNCES];
int       g_announce_count = 0;

/* 数据版本号，只存在内存里，每次启动从 1 开始 */
static int g_version = 1;

int db_version(void)
{
    return g_version;
}

void db_bump(void)
{
    g_version++;
    db_save();
}

const char *now_str(char *buf, int cap)
{
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    strftime(buf, cap, "%Y-%m-%d %H:%M", tm);
    return buf;
}

/* ---------- 查找 ---------- */

Student *db_find_student_by_account(const char *account)
{
    int i;
    for (i = 0; i < g_student_count; i++)
        if (strcmp(g_students[i].account, account) == 0) return &g_students[i];
    return NULL;
}

Student *db_find_student_by_sid(const char *sid)
{
    int i;
    for (i = 0; i < g_student_count; i++)
        if (strcmp(g_students[i].sid, sid) == 0) return &g_students[i];
    return NULL;
}

Student *db_find_student_by_id(int id)
{
    int i;
    for (i = 0; i < g_student_count; i++)
        if (g_students[i].id == id) return &g_students[i];
    return NULL;
}

Course *db_find_course(int id)
{
    int i;
    for (i = 0; i < g_course_count; i++)
        if (g_courses[i].id == id) return &g_courses[i];
    return NULL;
}

ClassInfo *db_find_class(const char *code)
{
    int i;
    for (i = 0; i < g_class_count; i++)
        if (strcmp(g_classes[i].code, code) == 0) return &g_classes[i];
    return NULL;
}

Score *db_find_score(int course_id, const char *sid)
{
    int i;
    for (i = 0; i < g_score_count; i++)
        if (g_scores[i].course_id == course_id &&
            strcmp(g_scores[i].sid, sid) == 0) return &g_scores[i];
    return NULL;
}

/* ---------- id 分配 ---------- */

int db_next_class_id(void)
{
    int i, max = 0;
    for (i = 0; i < g_class_count; i++)
        if (g_classes[i].id > max) max = g_classes[i].id;
    return max + 1;
}

int db_next_course_id(void)
{
    int i, max = 0;
    for (i = 0; i < g_course_count; i++)
        if (g_courses[i].id > max) max = g_courses[i].id;
    return max + 1;
}

int db_next_student_id(void)
{
    int i, max = 0;
    for (i = 0; i < g_student_count; i++)
        if (g_students[i].id > max) max = g_students[i].id;
    return max + 1;
}

int db_next_announce_id(void)
{
    int i, max = 0;
    for (i = 0; i < g_announce_count; i++)
        if (g_announces[i].id > max) max = g_announces[i].id;
    return max + 1;
}

/* ---------- 保存 ---------- */

int db_save(void)
{
    FILE *fp;
    int i;

    MAKE_DIR("data"); /* 目录已存在时返回值可忽略 */
    fp = fopen(DB_FILE, "wb");
    if (!fp) return 0;

    fprintf(fp, "T\t%s\t%s\t%s\n", g_teacher.account, g_teacher.password, g_teacher.name);

    for (i = 0; i < g_class_count; i++)
        fprintf(fp, "C\t%d\t%s\t%s\n",
                g_classes[i].id, g_classes[i].code, g_classes[i].name);

    for (i = 0; i < g_course_count; i++)
        fprintf(fp, "K\t%d\t%s\t%s\t%.2f\t%d\t%s\t%d\n",
                g_courses[i].id, g_courses[i].name, g_courses[i].class_code,
                g_courses[i].credit, g_courses[i].published, g_courses[i].publish_time,
                g_courses[i].dimension);

    for (i = 0; i < g_student_count; i++)
        fprintf(fp, "S\t%d\t%s\t%s\t%s\t%s\t%s\n",
                g_students[i].id, g_students[i].sid, g_students[i].name,
                g_students[i].class_code, g_students[i].account, g_students[i].password);

    for (i = 0; i < g_score_count; i++)
        fprintf(fp, "G\t%d\t%s\t%.2f\t%d\t%s\t%s\n",
                g_scores[i].course_id, g_scores[i].sid, g_scores[i].score,
                g_scores[i].published, g_scores[i].updated, g_scores[i].comment);

    for (i = 0; i < g_announce_count; i++)
        fprintf(fp, "A\t%d\t%s\t%s\t%s\n",
                g_announces[i].id, g_announces[i].title,
                g_announces[i].content, g_announces[i].time);

    fclose(fp);
    return 1;
}

/* ---------- 初始数据 ---------- */

static void seed_data(void)
{
    char t[24];
    int i;
    static const double demo_scores[4] = { 88, 92, 76, 85 };

    now_str(t, sizeof(t));

    strcpy(g_teacher.account, "cao");
    strcpy(g_teacher.password, "123456");
    strcpy(g_teacher.name, "曹老师");

    g_class_count = 1;
    g_classes[0].id = 1;
    strcpy(g_classes[0].code, "物联263");
    strcpy(g_classes[0].name, "物联网工程263班");

    g_course_count = 6;
    g_courses[0].id = 1;
    strcpy(g_courses[0].name, "数据结构");
    strcpy(g_courses[0].class_code, "物联263");
    g_courses[0].credit = 3.0;
    g_courses[0].dimension = 1; /* 算法思维 */
    g_courses[0].published = 0;
    g_courses[0].publish_time[0] = '\0';

    g_courses[1].id = 2;
    strcpy(g_courses[1].name, "嵌入式系统");
    strcpy(g_courses[1].class_code, "物联263");
    g_courses[1].credit = 3.0;
    g_courses[1].dimension = 2; /* 硬件实践 */
    g_courses[1].published = 0;
    g_courses[1].publish_time[0] = '\0';

    g_courses[2].id = 3;
    strcpy(g_courses[2].name, "通信原理");
    strcpy(g_courses[2].class_code, "物联263");
    g_courses[2].credit = 2.5;
    g_courses[2].dimension = 3; /* 网络通信 */
    g_courses[2].published = 0;
    g_courses[2].publish_time[0] = '\0';

    g_courses[3].id = 4;
    strcpy(g_courses[3].name, "物联网工程实践");
    strcpy(g_courses[3].class_code, "物联263");
    g_courses[3].credit = 2.0;
    g_courses[3].dimension = 5; /* 创新实践 */
    g_courses[3].published = 0;
    g_courses[3].publish_time[0] = '\0';

    g_courses[4].id = 5;
    strcpy(g_courses[4].name, "C语言程序设计");
    strcpy(g_courses[4].class_code, "物联263");
    g_courses[4].credit = 3.0;
    g_courses[4].dimension = 0; /* 编程基础 */
    g_courses[4].published = 0;
    g_courses[4].publish_time[0] = '\0';

    g_courses[5].id = 6;
    strcpy(g_courses[5].name, "物联网操作系统");
    strcpy(g_courses[5].class_code, "物联263");
    g_courses[5].credit = 2.5;
    g_courses[5].dimension = 4; /* 系统能力 */
    g_courses[5].published = 0;
    g_courses[5].publish_time[0] = '\0';

    g_student_count = 4;
    /* 学号、姓名、班级、账号、密码 —— 与导入表格一致 */
    g_students[0].id = 1;
    strcpy(g_students[0].sid, "326195000x1");
    strcpy(g_students[0].name, "陈皮子");
    strcpy(g_students[0].class_code, "物联263");
    strcpy(g_students[0].account, "326195000x1");
    strcpy(g_students[0].password, "123456");

    g_students[1].id = 2;
    strcpy(g_students[1].sid, "326195000x2");
    strcpy(g_students[1].name, "草皮子");
    strcpy(g_students[1].class_code, "物联263");
    strcpy(g_students[1].account, "326195000x2");
    strcpy(g_students[1].password, "123456");

    g_students[2].id = 3;
    strcpy(g_students[2].sid, "326195000x3");
    strcpy(g_students[2].name, "牛皮子");
    strcpy(g_students[2].class_code, "物联263");
    strcpy(g_students[2].account, "326195000x3");
    strcpy(g_students[2].password, "123456");

    g_students[3].id = 4;
    strcpy(g_students[3].sid, "326195000x4");
    strcpy(g_students[3].name, "鱼皮子");
    strcpy(g_students[3].class_code, "物联263");
    strcpy(g_students[3].account, "326195000x4");
    strcpy(g_students[3].password, "123456");

    /* 给“数据结构”预填 4 条草稿成绩，演示“老师发布 -> 学生收到” */
    g_score_count = 4;
    for (i = 0; i < 4; i++) {
        g_scores[i].course_id = 1;
        strcpy(g_scores[i].sid, g_students[i].sid);
        g_scores[i].score = demo_scores[i];
        g_scores[i].published = 0;
        strcpy(g_scores[i].updated, t);
        g_scores[i].comment[0] = '\0';
    }

    g_announce_count = 1;
    g_announces[0].id = 1;
    strcpy(g_announces[0].title, "系统已上线");
    strcpy(g_announces[0].content, "欢迎使用成绩管理系统。老师发布成绩后，同学们在这里即可查看。");
    strcpy(g_announces[0].time, t);
}

/* ---------- 读取 ---------- */

/* 按 Tab 切分一行，允许空字段 */
static int split_tabs(char *line, char *fields[], int max)
{
    int n = 0;
    char *p = line;
    while (n < max) {
        fields[n++] = p;
        p = strchr(p, '\t');
        if (!p) break;
        *p++ = '\0';
    }
    return n;
}

static void load_line(char *line)
{
    char *f[16];
    int n;

    if (line[0] == '\0') return;
    n = split_tabs(line, f, 16);

    if (line[0] == 'T' && n >= 4) {
        strcpy(g_teacher.account, f[1]);
        strcpy(g_teacher.password, f[2]);
        strcpy(g_teacher.name, f[3]);
    } else if (line[0] == 'C' && n >= 4 && g_class_count < MAX_CLASSES) {
        ClassInfo *c = &g_classes[g_class_count++];
        c->id = atoi(f[1]);
        strcpy(c->code, f[2]);
        strcpy(c->name, f[3]);
    } else if (line[0] == 'K' && n >= 7 && g_course_count < MAX_COURSES) {
        Course *k = &g_courses[g_course_count++];
        k->id = atoi(f[1]);
        strcpy(k->name, f[2]);
        strcpy(k->class_code, f[3]);
        k->credit = atof(f[4]);
        k->published = atoi(f[5]);
        strcpy(k->publish_time, f[6]);
        /* 老版本数据没有维度，按课程顺序补一个默认值 */
        k->dimension = (n >= 8) ? atoi(f[7]) : (k->id - 1) % 6;
        if (k->dimension < 0 || k->dimension > 5) k->dimension = 0;
    } else if (line[0] == 'S' && n >= 7 && g_student_count < MAX_STUDENTS) {
        Student *s = &g_students[g_student_count++];
        s->id = atoi(f[1]);
        strcpy(s->sid, f[2]);
        strcpy(s->name, f[3]);
        strcpy(s->class_code, f[4]);
        strcpy(s->account, f[5]);
        strcpy(s->password, f[6]);
    } else if (line[0] == 'G' && n >= 6 && g_score_count < MAX_SCORES) {
        Score *g = &g_scores[g_score_count++];
        g->course_id = atoi(f[1]);
        strcpy(g->sid, f[2]);
        g->score = atof(f[3]);
        g->published = atoi(f[4]);
        strcpy(g->updated, f[5]);
        if (n >= 7) strcpy(g->comment, f[6]);
        else g->comment[0] = '\0';
    } else if (line[0] == 'A' && n >= 5 && g_announce_count < MAX_ANNOUNCES) {
        Announce *a = &g_announces[g_announce_count++];
        a->id = atoi(f[1]);
        strcpy(a->title, f[2]);
        strcpy(a->content, f[3]);
        strcpy(a->time, f[4]);
    }
}

void db_init(void)
{
    FILE *fp = fopen(DB_FILE, "rb");
    char line[2048];

    if (!fp) {
        seed_data();
        db_save();
        return;
    }

    while (fgets(line, sizeof(line), fp)) {
        int len = (int)strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r'))
            line[--len] = '\0';
        load_line(line);
    }
    fclose(fp);

    if (g_student_count == 0 && g_course_count == 0) {
        seed_data();
        db_save();
    }
}
