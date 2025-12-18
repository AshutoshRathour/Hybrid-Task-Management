#include "db.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sqlite3.h>

/*
  Notes:
  - All functions return 1 on success, 0 on failure.
  - Uses prepared statements to avoid SQL injection and quoting issues.
  - Ensures sqlite3_open is checked and sqlite3_close always called.
*/

static int exec_sql(sqlite3 *db, const char *sql) {
    char *err = NULL;
    int rc = sqlite3_exec(db, sql, 0, 0, &err);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "SQL error: %s\n  SQL: %s\n", err ? err : "unknown", sql);
        sqlite3_free(err);
        return 0;
    }
    return 1;
}

int initDatabase(const char *dbName) {
    sqlite3 *db = NULL;
    if (sqlite3_open(dbName, &db) != SQLITE_OK) {
        fprintf(stderr, "initDatabase: Can't open database '%s': %s\n", dbName, sqlite3_errmsg(db));
        if (db) sqlite3_close(db);
        return 0;
    }

    // Create tables one by one and check errors
    const char *sql_departments =
        "CREATE TABLE IF NOT EXISTS Departments ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT, "
        "name TEXT NOT NULL, "
        "org TEXT);";
    if (!exec_sql(db, sql_departments)) { sqlite3_close(db); return 0; }

    const char *sql_faculty =
        "CREATE TABLE IF NOT EXISTS Faculty ("
        "id TEXT PRIMARY KEY, "
        "name TEXT NOT NULL, "
        "subject TEXT, "
        "dept TEXT);";
    if (!exec_sql(db, sql_faculty)) { sqlite3_close(db); return 0; }

    const char *sql_tasks =
        "CREATE TABLE IF NOT EXISTS Tasks ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT, "
        "name TEXT NOT NULL, "
        "priority INTEGER, "
        "faculty_id TEXT, "
        "FOREIGN KEY(faculty_id) REFERENCES Faculty(id));";
    if (!exec_sql(db, sql_tasks)) { sqlite3_close(db); return 0; }

    const char *sql_contacts =
        "CREATE TABLE IF NOT EXISTS ContactMessages ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT, "
        "name TEXT, "
        "email TEXT, "
        "message TEXT, "
        "created_at DATETIME DEFAULT CURRENT_TIMESTAMP);";
    if (!exec_sql(db, sql_contacts)) { sqlite3_close(db); return 0; }

    sqlite3_close(db);
    return 1;
}

int addDeptToDB(const char *deptName, const char *orgName) {
    if (!deptName) return 0;
    sqlite3 *db = NULL;
    if (sqlite3_open("organization.db", &db) != SQLITE_OK) {
        fprintf(stderr, "addDeptToDB: Can't open DB: %s\n", sqlite3_errmsg(db));
        if (db) sqlite3_close(db);
        return 0;
    }

    const char *sql = "INSERT OR REPLACE INTO Departments (name, org) VALUES (?, ?);";
    sqlite3_stmt *stmt = NULL;
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, NULL);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "addDeptToDB: prepare failed: %s\n", sqlite3_errmsg(db));
        sqlite3_close(db);
        return 0;
    }

    sqlite3_bind_text(stmt, 1, deptName, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, orgName ? orgName : "", -1, SQLITE_TRANSIENT);

    rc = sqlite3_step(stmt);
    if (rc != SQLITE_DONE) {
        fprintf(stderr, "addDeptToDB: step failed: %s\n", sqlite3_errmsg(db));
        sqlite3_finalize(stmt);
        sqlite3_close(db);
        return 0;
    }

    sqlite3_finalize(stmt);
    sqlite3_close(db);
    return 1;
}

int addFacultyToDB(const char *id, const char *name, const char *subject, const char *deptName) {
    if (!id || !name) return 0;
    sqlite3 *db = NULL;
    if (sqlite3_open("organization.db", &db) != SQLITE_OK) {
        fprintf(stderr, "addFacultyToDB: Can't open DB: %s\n", sqlite3_errmsg(db));
        if (db) sqlite3_close(db);
        return 0;
    }

    const char *sql = "INSERT OR REPLACE INTO Faculty (id, name, subject, dept) VALUES (?, ?, ?, ?);";
    sqlite3_stmt *stmt = NULL;
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, NULL);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "addFacultyToDB: prepare failed: %s\n", sqlite3_errmsg(db));
        sqlite3_close(db);
        return 0;
    }

    sqlite3_bind_text(stmt, 1, id, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, name, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, subject ? subject : "", -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, deptName ? deptName : "", -1, SQLITE_TRANSIENT);

    rc = sqlite3_step(stmt);
    if (rc != SQLITE_DONE) {
        fprintf(stderr, "addFacultyToDB: step failed: %s\n", sqlite3_errmsg(db));
        sqlite3_finalize(stmt);
        sqlite3_close(db);
        return 0;
    }

    sqlite3_finalize(stmt);
    sqlite3_close(db);
    return 1;
}

int addTaskToDB(const char *taskName, int priority, const char *facultyId) {
    if (!taskName) return 0;
    sqlite3 *db = NULL;
    if (sqlite3_open("organization.db", &db) != SQLITE_OK) {
        fprintf(stderr, "addTaskToDB: Can't open DB: %s\n", sqlite3_errmsg(db));
        if (db) sqlite3_close(db);
        return 0;
    }

    const char *sql = "INSERT INTO Tasks (name, priority, faculty_id) VALUES (?, ?, ?);";
    sqlite3_stmt *stmt = NULL;
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, NULL);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "addTaskToDB: prepare failed: %s\n", sqlite3_errmsg(db));
        sqlite3_close(db);
        return 0;
    }

    sqlite3_bind_text(stmt, 1, taskName, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 2, priority);
    sqlite3_bind_text(stmt, 3, facultyId ? facultyId : "", -1, SQLITE_TRANSIENT);

    rc = sqlite3_step(stmt);
    if (rc != SQLITE_DONE) {
        fprintf(stderr, "addTaskToDB: step failed: %s\n", sqlite3_errmsg(db));
        sqlite3_finalize(stmt);
        sqlite3_close(db);
        return 0;
    }

    sqlite3_finalize(stmt);
    sqlite3_close(db);
    return 1;
}

int deleteTaskFromDB(const char *taskName, const char *facultyId) {
    if (!taskName || !facultyId) return 0;
    sqlite3 *db = NULL;
    if (sqlite3_open("organization.db", &db) != SQLITE_OK) {
        fprintf(stderr, "deleteTaskFromDB: Can't open DB: %s\n", sqlite3_errmsg(db));
        if (db) sqlite3_close(db);
        return 0;
    }

    const char *sql = "DELETE FROM Tasks WHERE name = ? AND faculty_id = ?;";
    sqlite3_stmt *stmt = NULL;
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, NULL);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "deleteTaskFromDB: prepare failed: %s\n", sqlite3_errmsg(db));
        sqlite3_close(db);
        return 0;
    }

    sqlite3_bind_text(stmt, 1, taskName, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, facultyId, -1, SQLITE_TRANSIENT);

    rc = sqlite3_step(stmt);
    if (rc != SQLITE_DONE && rc != SQLITE_ROW) {
        // DELETE returns SQLITE_DONE on success
        fprintf(stderr, "deleteTaskFromDB: step failed: %s\n", sqlite3_errmsg(db));
        sqlite3_finalize(stmt);
        sqlite3_close(db);
        return 0;
    }

    sqlite3_finalize(stmt);
    sqlite3_close(db);
    return 1;
}

int addContactMessageToDB(const char *name, const char *email, const char *message) {
    if (!message) return 0;
    sqlite3 *db = NULL;
    if (sqlite3_open("organization.db", &db) != SQLITE_OK) {
        fprintf(stderr, "addContactMessageToDB: Can't open DB: %s\n", sqlite3_errmsg(db));
        if (db) sqlite3_close(db);
        return 0;
    }

    const char *sql = "INSERT INTO ContactMessages (name, email, message) VALUES (?, ?, ?);";
    sqlite3_stmt *stmt = NULL;
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, NULL);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "addContactMessageToDB: prepare failed: %s\n", sqlite3_errmsg(db));
        sqlite3_close(db);
        return 0;
    }

    sqlite3_bind_text(stmt, 1, name ? name : "", -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, email ? email : "", -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, message, -1, SQLITE_TRANSIENT);

    rc = sqlite3_step(stmt);
    if (rc != SQLITE_DONE) {
        fprintf(stderr, "addContactMessageToDB: step failed: %s\n", sqlite3_errmsg(db));
        sqlite3_finalize(stmt);
        sqlite3_close(db);
        return 0;
    }

    sqlite3_finalize(stmt);
    sqlite3_close(db);
    return 1;
}
