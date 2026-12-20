#ifndef PROTOCOL_COMMAND_H
#define PROTOCOL_COMMAND_H

#include "../net/connection.h"

void command_handle(Connection *c);
void command_auth_result(Connection *c, const AuthResult *result);

#endif
