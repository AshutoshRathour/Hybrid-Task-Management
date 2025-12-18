#ifndef DB_H
#define DB_H

#include <sqlite3.h>

// Returns 1 on success, 0 on failure.

// Initialize database and tables (creates file if not exist)
int initDatabase(const char *dbName);

// Add department to database (inserts or replaces)
int addDeptToDB(const char *deptName, const char *orgName);

// Add faculty to database (inserts or replaces)
int addFacultyToDB(const char *id, const char *name, const char *subject, const char *deptName);

// Add task to database
int addTaskToDB(const char *taskName, int priority, const char *facultyId);

// Delete task from database
int deleteTaskFromDB(const char *taskName, const char *facultyId);

// Add contact message to database
int addContactMessageToDB(const char *name, const char *email, const char *message);

#endif // DB_H
