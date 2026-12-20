#include "account.h"

#include <errno.h>
#include <sodium.h>
#include <sqlite3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static sqlite3 *db;
static char dummy_hash[crypto_pwhash_STRBYTES];

static bool hash_password(char *hash, const char *password)
{
    return crypto_pwhash_str_alg(hash, password, strlen(password),
                                 crypto_pwhash_OPSLIMIT_INTERACTIVE,
                                 crypto_pwhash_MEMLIMIT_INTERACTIVE,
                                 crypto_pwhash_ALG_ARGON2ID13) == 0;
}

bool account_open(void)
{
    if (sodium_init() < 0 || !hash_password(dummy_hash, "dummy verification")) {
        fprintf(stderr, "Cannot initialize password hashing\n");
        return false;
    }
    const char *path = getenv("MASOI_DB");
    if (!path || !*path) {
        if (mkdir("data", 0700) && errno != EEXIST) {
            perror("data");
            return false;
        }
        path = "data/users.db";
    }
    const char schema[] =
        "CREATE TABLE IF NOT EXISTS users ("
        "id INTEGER PRIMARY KEY, username TEXT NOT NULL COLLATE NOCASE UNIQUE,"
        "password_hash TEXT NOT NULL, created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP);"
        "CREATE TABLE IF NOT EXISTS avatars (user_id INTEGER PRIMARY KEY REFERENCES users(id),"
        "avatar INTEGER NOT NULL)";
    if (sqlite3_open(path, &db) != SQLITE_OK ||
        sqlite3_busy_timeout(db, 1000) != SQLITE_OK ||
        sqlite3_exec(db, schema, NULL, NULL, NULL) != SQLITE_OK) {
        fprintf(stderr, "SQLite: %s\n", sqlite3_errmsg(db));
        account_close();
        return false;
    }
    return true;
}

void account_close(void)
{
    sqlite3_close(db);
    db = NULL;
}

static AuthStatus create_user(const AuthRequest *request)
{
    char hash[crypto_pwhash_STRBYTES];
    if (!hash_password(hash, request->password))
        return STORAGE_ERROR;

    sqlite3_stmt *stmt = NULL;
    const char sql[] = "INSERT INTO users (username, password_hash) VALUES (?, ?)";
    AuthStatus status = STORAGE_ERROR;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) == SQLITE_OK &&
        sqlite3_bind_text(stmt, 1, request->username, -1, SQLITE_STATIC) == SQLITE_OK &&
        sqlite3_bind_text(stmt, 2, hash, -1, SQLITE_STATIC) == SQLITE_OK) {
        if (sqlite3_step(stmt) == SQLITE_DONE)
            status = AUTH_OK;
        else if (sqlite3_extended_errcode(db) == SQLITE_CONSTRAINT_UNIQUE)
            status = NAME_TAKEN;
    }
    sqlite3_finalize(stmt);
    sodium_memzero(hash, sizeof(hash));
    return status;
}

static AuthStatus verify_user(const AuthRequest *request, AuthResult *result)
{
    const char sql[] = "SELECT id, username, password_hash, avatar FROM users "
                       "LEFT JOIN avatars ON user_id = id WHERE username = ?";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK ||
        sqlite3_bind_text(stmt, 1, request->username, -1, SQLITE_STATIC) != SQLITE_OK) {
        sqlite3_finalize(stmt);
        return STORAGE_ERROR;
    }

    int rc = sqlite3_step(stmt);
    char hash[crypto_pwhash_STRBYTES] = {0};
    if (rc == SQLITE_ROW) {
        const char *name = (const char *)sqlite3_column_text(stmt, 1);
        const char *stored = (const char *)sqlite3_column_text(stmt, 2);
        if (!name || !stored || strlen(name) > NAME_MAX_LEN || strlen(stored) >= sizeof(hash)) {
            sqlite3_finalize(stmt);
            return STORAGE_ERROR;
        }
        result->user_id = sqlite3_column_int64(stmt, 0);
        result->avatar = sqlite3_column_int(stmt, 3);
        strcpy(result->username, name);
        strcpy(hash, stored);
    } else if (rc == SQLITE_DONE) {
        // Vẫn kiểm tra một hash khi tài khoản không tồn tại.
        strcpy(hash, dummy_hash);
    } else {
        sqlite3_finalize(stmt);
        return STORAGE_ERROR;
    }
    sqlite3_finalize(stmt);
    int match = crypto_pwhash_str_verify(hash, request->password, strlen(request->password));
    sodium_memzero(hash, sizeof(hash));
    return rc == SQLITE_ROW && match == 0 ? AUTH_OK : INVALID_CREDENTIALS;
}

static AuthStatus save_avatar(const AuthRequest *request)
{
    sqlite3_stmt *stmt = NULL;
    const char sql[] = "INSERT INTO avatars (user_id, avatar) VALUES (?, ?) "
                       "ON CONFLICT(user_id) DO UPDATE SET avatar = excluded.avatar";
    bool ok = sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) == SQLITE_OK &&
              sqlite3_bind_int64(stmt, 1, request->user_id) == SQLITE_OK &&
              sqlite3_bind_int(stmt, 2, request->avatar) == SQLITE_OK &&
              sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return ok ? AUTH_OK : STORAGE_ERROR;
}

void account_execute(const AuthRequest *request, AuthResult *result)
{
    *result = (AuthResult){.connection_id = request->connection_id, .action = request->action};
    strcpy(result->id, request->id);
    if (request->action == SET_AVATAR) {
        result->avatar = request->avatar;
        result->status = save_avatar(request);
    } else {
        result->status = request->action == REGISTER ? create_user(request) : verify_user(request, result);
    }
}
