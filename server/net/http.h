#ifndef NET_HTTP_H
#define NET_HTTP_H

#include "connection.h"

bool http_load_assets(void);
size_t http_request(Connection *c, const unsigned char *data, size_t size);

#endif
