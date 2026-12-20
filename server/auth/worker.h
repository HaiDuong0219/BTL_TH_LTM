#ifndef AUTH_WORKER_H
#define AUTH_WORKER_H

#include "account.h"

int worker_start(void);
bool worker_submit(const AuthRequest *request);
bool worker_result(AuthResult *result);
void worker_stop(void);

#endif
