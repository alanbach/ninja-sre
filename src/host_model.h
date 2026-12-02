#ifndef HOST_MODEL_H
#define HOST_MODEL_H

#include <stddef.h>

typedef enum {
    HOST_ROLE_UNKNOWN = 0,
    HOST_ROLE_JUMP,
    HOST_ROLE_CONTROL,
    HOST_ROLE_COMPUTE,
    HOST_ROLE_STORAGE,
    HOST_ROLE_GUEST,
    HOST_ROLE_SWITCH
} HostRole;

HostRole host_role(const char *host);
const char *host_role_label(HostRole role);
int host_is_linux(const char *host);
int host_tool_available(const char *host, const char *tool, const char *full_cmd);
const char *host_tool_path(const char *tool);
int host_service_available(const char *host, const char *unit);
size_t host_services(const char *host, const char **out, size_t cap);
size_t host_tools(const char *host, const char **out, size_t cap);

#endif
