#ifndef AUTH_ACCOUNT_H
#define AUTH_ACCOUNT_H

#include <stdbool.h>
#include <stdint.h>

enum { NAME_MAX_LEN = 24, PASSWORD_BYTES = 512, REQUEST_ID_LEN = 64, AVATAR_COUNT = 10 };

typedef enum { REGISTER, LOGIN, SET_AVATAR } AuthAction;
typedef enum { AUTH_OK, NAME_TAKEN, INVALID_CREDENTIALS, STORAGE_ERROR } AuthStatus;

typedef struct {
    uint64_t connection_id;
    char id[REQUEST_ID_LEN + 1];
    AuthAction action;
    int64_t user_id;
    int avatar;
    char username[NAME_MAX_LEN + 1];
    char password[PASSWORD_BYTES + 1];
} AuthRequest;

typedef struct {
    uint64_t connection_id;
    char id[REQUEST_ID_LEN + 1];
    AuthAction action;
    AuthStatus status;
    int64_t user_id;
    int avatar;
    char username[NAME_MAX_LEN + 1];
} AuthResult;

bool account_open(void);
void account_close(void);
void account_execute(const AuthRequest *request, AuthResult *result);

#endif
