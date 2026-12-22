/* Optional SQL drivers loaded at runtime: BAL remains buildable without SQL libraries. */
#include "sql_runtime.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#ifndef _WIN32
#include <dlfcn.h>
#endif

typedef struct sqlite3 sqlite3;
typedef struct sqlite3_stmt sqlite3_stmt;
typedef struct pg_conn PGconn;
typedef struct pg_result PGresult;

typedef struct {
    void *library;
    int (*open)(const char *, sqlite3 **);
    int (*close)(sqlite3 *);
    const char *(*errmsg)(sqlite3 *);
    int (*prepare)(sqlite3 *, const char *, int, sqlite3_stmt **, const char **);
    int (*step)(sqlite3_stmt *);
    int (*finalize)(sqlite3_stmt *);
    int (*column_count)(sqlite3_stmt *);
    const char *(*column_name)(sqlite3_stmt *, int);
    int (*column_type)(sqlite3_stmt *, int);
    long long (*column_int64)(sqlite3_stmt *, int);
    double (*column_double)(sqlite3_stmt *, int);
    const unsigned char *(*column_text)(sqlite3_stmt *, int);
    int (*changes)(sqlite3 *);
} SqliteApi;

typedef struct {
    void *library;
    PGconn *(*connect)(const char *);
    int (*status)(const PGconn *);
    char *(*error)(const PGconn *);
    void (*finish)(PGconn *);
    PGresult *(*exec)(PGconn *, const char *);
    int (*result_status)(const PGresult *);
    int (*ntuples)(const PGresult *);
    int (*nfields)(const PGresult *);
    char *(*fname)(const PGresult *, int);
    unsigned int (*ftype)(const PGresult *, int);
    int (*isnull)(const PGresult *, int, int);
    char *(*value)(const PGresult *, int, int);
    char *(*cmd_tuples)(PGresult *);
    void (*clear)(PGresult *);
} PgApi;

typedef struct { int used; int is_pg; void *connection; } SqlConnection;
static SqlConnection connections[32];
static SqliteApi sq;
static PgApi pg;
static char last_error[512];

static void sql_set_error(char *out, unsigned long size, const char *message) {
    if (!message) message = "unknown SQL error";
    snprintf(last_error, sizeof(last_error), "%s", message);
    if (out && size) snprintf(out, (size_t)size, "%s", last_error);
}
#ifndef _WIN32
#define LOAD_FN(lib, field, symbol) do { *(void **)(&(lib).field) = dlsym((lib).library, symbol); if (!(lib).field) return 0; } while (0)
static int load_sqlite(void) {
    if (sq.library && sq.open) return 1;
    if (sq.library) { dlclose(sq.library); memset(&sq, 0, sizeof(sq)); }
    const char *names[] = {"libsqlite3.so", "libsqlite3.so.0", "libsqlite3.dylib", NULL};
    for (int i=0; names[i] && !sq.library; i++) sq.library=dlopen(names[i], RTLD_NOW|RTLD_LOCAL);
    if (!sq.library) return 0;
    LOAD_FN(sq,open,"sqlite3_open"); LOAD_FN(sq,close,"sqlite3_close");
    LOAD_FN(sq,errmsg,"sqlite3_errmsg"); LOAD_FN(sq,prepare,"sqlite3_prepare_v2");
    LOAD_FN(sq,step,"sqlite3_step"); LOAD_FN(sq,finalize,"sqlite3_finalize");
    LOAD_FN(sq,column_count,"sqlite3_column_count"); LOAD_FN(sq,column_name,"sqlite3_column_name");
    LOAD_FN(sq,column_type,"sqlite3_column_type"); LOAD_FN(sq,column_int64,"sqlite3_column_int64");
    LOAD_FN(sq,column_double,"sqlite3_column_double"); LOAD_FN(sq,column_text,"sqlite3_column_text");
    LOAD_FN(sq,changes,"sqlite3_changes"); return 1;
}
static int load_pg(void) {
    if (pg.library && pg.connect) return 1;
    if (pg.library) { dlclose(pg.library); memset(&pg, 0, sizeof(pg)); }
    const char *names[] = {"libpq.so", "libpq.so.5", "libpq.dylib", NULL};
    for (int i=0; names[i] && !pg.library; i++) pg.library=dlopen(names[i], RTLD_NOW|RTLD_LOCAL);
    if (!pg.library) return 0;
    LOAD_FN(pg,connect,"PQconnectdb"); LOAD_FN(pg,status,"PQstatus");
    LOAD_FN(pg,error,"PQerrorMessage"); LOAD_FN(pg,finish,"PQfinish");
    LOAD_FN(pg,exec,"PQexec"); LOAD_FN(pg,result_status,"PQresultStatus");
    LOAD_FN(pg,ntuples,"PQntuples"); LOAD_FN(pg,nfields,"PQnfields");
    LOAD_FN(pg,fname,"PQfname"); LOAD_FN(pg,ftype,"PQftype");
    LOAD_FN(pg,isnull,"PQgetisnull"); LOAD_FN(pg,value,"PQgetvalue");
    LOAD_FN(pg,cmd_tuples,"PQcmdTuples"); LOAD_FN(pg,clear,"PQclear"); return 1;
}
#else
static int load_sqlite(void) { return 0; }
static int load_pg(void) { return 0; }
#endif

static SqlConnection *get_connection(int handle) {
    if (handle < 1 || handle > 32 || !connections[handle-1].used) return NULL;
    return &connections[handle-1];
}
int bal_sql_open(const char *driver, const char *config, char *error, unsigned long error_size) {
    if (!driver || !config) { sql_set_error(error,error_size,"driver and connection configuration are required"); return 0; }
    int slot=-1; for(int i=0;i<32;i++) if(!connections[i].used){slot=i;break;}
    if(slot<0){sql_set_error(error,error_size,"BAL SQL connection limit (32) reached");return 0;}
    if(strcmp(driver,"sqlite")==0 || strcmp(driver,"sqlite3")==0) {
        if(!load_sqlite()){sql_set_error(error,error_size,"SQLite library not found; install the SQLite runtime library");return 0;}
        sqlite3 *db=NULL; int rc=sq.open(config,&db);
        if(rc!=0){sql_set_error(error,error_size,db?sq.errmsg(db):"could not open SQLite database");if(db)sq.close(db);return 0;}
        connections[slot]=(SqlConnection){1,0,db}; return slot+1;
    }
    if(strcmp(driver,"postgres")==0 || strcmp(driver,"postgresql")==0) {
        if(!load_pg()){sql_set_error(error,error_size,"PostgreSQL libpq library not found; install libpq");return 0;}
        PGconn *db=pg.connect(config);
        if(!db || pg.status(db)!=0){sql_set_error(error,error_size,db?pg.error(db):"could not create PostgreSQL connection");if(db)pg.finish(db);return 0;}
        connections[slot]=(SqlConnection){1,1,db}; return slot+1;
    }
    sql_set_error(error,error_size,"unsupported SQL driver; use 'sqlite' or 'postgres'"); return 0;
}
int bal_sql_close(int handle, char *error, unsigned long error_size) {
    SqlConnection *c=get_connection(handle); if(!c){sql_set_error(error,error_size,"invalid or closed SQL connection handle");return 0;}
    if(c->is_pg)pg.finish((PGconn *)c->connection);else if(sq.close((sqlite3 *)c->connection)!=0){sql_set_error(error,error_size,"SQLite could not close the database (outstanding statements may exist)");return 0;}
    memset(c,0,sizeof(*c));return 1;
}
int bal_sql_exec(int handle, const char *query, long long *changes, char *error, unsigned long error_size) {
    SqlConnection *c=get_connection(handle); if(!c||!query){sql_set_error(error,error_size,"invalid SQL connection or query");return 0;}
    if(c->is_pg){PGresult *r=pg.exec((PGconn *)c->connection,query);if(!r){sql_set_error(error,error_size,pg.error((PGconn *)c->connection));return 0;}int status=pg.result_status(r);if(status!=1&&status!=2){sql_set_error(error,error_size,pg.error((PGconn *)c->connection));pg.clear(r);return 0;}char *n=pg.cmd_tuples(r);if(changes)*changes=n&&*n?atoll(n):0;pg.clear(r);return 1;}
    sqlite3 *db=(sqlite3 *)c->connection;sqlite3_stmt *stmt=NULL;int rc=sq.prepare(db,query,-1,&stmt,NULL);if(rc!=0){sql_set_error(error,error_size,sq.errmsg(db));return 0;}rc=sq.step(stmt);if(rc!=101&&rc!=100){sql_set_error(error,error_size,sq.errmsg(db));sq.finalize(stmt);return 0;}while(rc==100)rc=sq.step(stmt);if(rc!=101){sql_set_error(error,error_size,sq.errmsg(db));sq.finalize(stmt);return 0;}if(changes)*changes=sq.changes(db);sq.finalize(stmt);return 1;
}
int bal_sql_query(int handle, const char *query, BalSqlResult *out, char *error, unsigned long error_size) {
    SqlConnection *c=get_connection(handle);if(!c||!query||!out){sql_set_error(error,error_size,"invalid SQL connection, query, or result buffer");return 0;}memset(out,0,sizeof(*out));
    if(c->is_pg){PGresult *r=pg.exec((PGconn *)c->connection,query);if(!r){sql_set_error(error,error_size,pg.error((PGconn *)c->connection));return 0;}if(pg.result_status(r)!=2){sql_set_error(error,error_size,pg.error((PGconn *)c->connection));pg.clear(r);return 0;}int cols=pg.nfields(r),rows=pg.ntuples(r);if(cols>BAL_SQL_MAX_COLUMNS||rows>BAL_SQL_MAX_ROWS){sql_set_error(error,error_size,"SQL result exceeds BAL limits (256 rows, 64 columns)");pg.clear(r);return 0;}out->column_count=cols;out->row_count=rows;for(int j=0;j<cols;j++)snprintf(out->columns[j],sizeof(out->columns[j]),"%s",pg.fname(r,j));for(int i=0;i<rows;i++)for(int j=0;j<cols;j++){BalSqlCell *cell=&out->rows[i][j];cell->is_null=pg.isnull(r,i,j);if(!cell->is_null){char *v=pg.value(r,i,j);snprintf(cell->value,sizeof(cell->value),"%s",v?v:"");unsigned int oid=pg.ftype(r,j);if(oid==20||oid==21||oid==23||oid==700||oid==701||oid==1700){char *end=NULL;double n=strtod(cell->value,&end);if(end&&*end=='\0'){cell->is_number=1;cell->number=n;}}}}pg.clear(r);return 1;}
    sqlite3 *db=(sqlite3 *)c->connection;sqlite3_stmt *stmt=NULL;int rc=sq.prepare(db,query,-1,&stmt,NULL);if(rc!=0){sql_set_error(error,error_size,sq.errmsg(db));return 0;}int cols=sq.column_count(stmt);if(cols>BAL_SQL_MAX_COLUMNS){sql_set_error(error,error_size,"SQL result exceeds BAL limit of 64 columns");sq.finalize(stmt);return 0;}out->column_count=cols;for(int j=0;j<cols;j++)snprintf(out->columns[j],sizeof(out->columns[j]),"%s",sq.column_name(stmt,j));while((rc=sq.step(stmt))==100){if(out->row_count>=BAL_SQL_MAX_ROWS){sql_set_error(error,error_size,"SQL result exceeds BAL limit of 256 rows");sq.finalize(stmt);return 0;}int i=out->row_count++;for(int j=0;j<cols;j++){BalSqlCell *cell=&out->rows[i][j];int type=sq.column_type(stmt,j);if(type==5){cell->is_null=1;}else if(type==1){cell->is_number=1;cell->number=(double)sq.column_int64(stmt,j);snprintf(cell->value,sizeof(cell->value),"%.0f",cell->number);}else if(type==2){cell->is_number=1;cell->number=sq.column_double(stmt,j);snprintf(cell->value,sizeof(cell->value),"%.15g",cell->number);}else{const unsigned char *v=sq.column_text(stmt,j);snprintf(cell->value,sizeof(cell->value),"%s",v?(const char *)v:"");}}}if(rc!=101){sql_set_error(error,error_size,sq.errmsg(db));sq.finalize(stmt);return 0;}sq.finalize(stmt);return 1;
}
void bal_sql_shutdown(void){for(int i=0;i<32;i++)if(connections[i].used){if(connections[i].is_pg)pg.finish((PGconn *)connections[i].connection);else if(sq.close)sq.close((sqlite3 *)connections[i].connection);memset(&connections[i],0,sizeof(connections[i]));}}
