#ifndef BAL_SQL_RUNTIME_H
#define BAL_SQL_RUNTIME_H

#define BAL_SQL_MAX_ROWS 256
#define BAL_SQL_MAX_COLUMNS 64
#define BAL_SQL_CELL_SIZE 512

typedef struct {
    char value[BAL_SQL_CELL_SIZE];
    double number;
    int is_number;
    int is_null;
} BalSqlCell;

typedef struct {
    int row_count;
    int column_count;
    char columns[BAL_SQL_MAX_COLUMNS][128];
    BalSqlCell rows[BAL_SQL_MAX_ROWS][BAL_SQL_MAX_COLUMNS];
} BalSqlResult;

int bal_sql_open(const char *driver, const char *config, char *error, unsigned long error_size);
int bal_sql_close(int handle, char *error, unsigned long error_size);
int bal_sql_exec(int handle, const char *query, long long *changes, char *error, unsigned long error_size);
int bal_sql_query(int handle, const char *query, BalSqlResult *result, char *error, unsigned long error_size);
void bal_sql_shutdown(void);

#endif
