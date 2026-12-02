#include "host_model.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

static int starts_ci(const char *s, const char *p) {
    while (*p) {
        if (!*s || toupper((unsigned char)*s) != toupper((unsigned char)*p))
            return 0;
        s++;
        p++;
    }
    return 1;
}

static int equal_ci(const char *a, const char *b) {
    while (*a && *b) {
        if (toupper((unsigned char)*a) != toupper((unsigned char)*b))
            return 0;
        a++;
        b++;
    }
    return *a == 0 && *b == 0;
}

static int contains_ci(const char *h, const char *n) {
    if (!n || !*n)
        return 1;
    size_t nn = strlen(n);
    for (; *h; h++) {
        size_t i = 0;
        while (i < nn && h[i] && toupper((unsigned char)h[i]) == toupper((unsigned char)n[i]))
            i++;
        if (i == nn)
            return 1;
    }
    return 0;
}

/* Host identity constrains which simulated tools/services are available. */
HostRole host_role(const char *host) {
    if (!host)
        return HOST_ROLE_UNKNOWN;
    if (equal_ci(host, "JUMP-01") || equal_ci(host, "OPS-JUMP"))
        return HOST_ROLE_JUMP;
    if (starts_ci(host, "CTRL-"))
        return HOST_ROLE_CONTROL;
    if (starts_ci(host, "CMP-"))
        return HOST_ROLE_COMPUTE;
    if (starts_ci(host, "CEPH-"))
        return HOST_ROLE_STORAGE;
    if (starts_ci(host, "APP-") || starts_ci(host, "WEB-") || starts_ci(host, "BATCH-") ||
        starts_ci(host, "PROBE-"))
        return HOST_ROLE_GUEST;
    if (starts_ci(host, "TOR-") || equal_ci(host, "TOR-SW-01"))
        return HOST_ROLE_SWITCH;
    return HOST_ROLE_UNKNOWN;
}

const char *host_role_label(HostRole r) {
    switch (r) {
    case HOST_ROLE_JUMP:
        return "management jump host";
    case HOST_ROLE_CONTROL:
        return "OpenStack controller";
    case HOST_ROLE_COMPUTE:
        return "OpenStack compute";
    case HOST_ROLE_STORAGE:
        return "Ceph storage";
    case HOST_ROLE_GUEST:
        return "tenant virtual machine";
    case HOST_ROLE_SWITCH:
        return "top-of-rack switch";
    default:
        return "unknown";
    }
}

int host_is_linux(const char *host) {
    HostRole r = host_role(host);
    return r != HOST_ROLE_SWITCH && r != HOST_ROLE_UNKNOWN;
}

static const char *common_tools[] = {
    "sh",         "bash",        "ssh",       "ping",     "ip",          "ss",
    "curl",       "journalctl",  "systemctl", "hostname", "hostnamectl", "whoami",
    "date",       "timedatectl", "cat",       "ls",       "df",          "du",
    "find",       "grep",        "tail",      "head",     "wc",          "tcpdump",
    "resolvectl", "dig",         "host",      "nslookup", "getent",      "tracepath",
    "openssl",    "dmesg",       "lscpu",     "command",  "which",       NULL};
static int in_list(const char *tool, const char *const *list) {
    for (int i = 0; list[i]; i++)
        if (equal_ci(tool, list[i]))
            return 1;
    return 0;
}

int host_tool_available(const char *host, const char *tool, const char *full_cmd) {
    HostRole r = host_role(host);
    if (!tool || !*tool)
        return 1;
    if (equal_ci(tool, "ninja-role"))
        return host_is_linux(host);
    if (in_list(tool, common_tools))
        return host_is_linux(host);
    if (equal_ci(tool, "openstack") || equal_ci(tool, "juju"))
        return r == HOST_ROLE_JUMP;
    if (equal_ci(tool, "ovn-nbctl") || equal_ci(tool, "ovn-sbctl") || equal_ci(tool, "ovn-trace"))
        return r == HOST_ROLE_CONTROL;
    if (equal_ci(tool, "ovn-controller"))
        return r == HOST_ROLE_COMPUTE;
    if (equal_ci(tool, "ovn-appctl")) {
        if (full_cmd && contains_ci(full_cmd, "ovn-controller"))
            return r == HOST_ROLE_COMPUTE;
        if (full_cmd && (contains_ci(full_cmd, "ovsdb-server") ||
                         contains_ci(full_cmd, "ovnnb_db") || contains_ci(full_cmd, "ovnsb_db")))
            return r == HOST_ROLE_CONTROL;
        return r == HOST_ROLE_CONTROL || r == HOST_ROLE_COMPUTE;
    }
    if (equal_ci(tool, "ovs-vsctl") || equal_ci(tool, "ovs-ofctl") || equal_ci(tool, "ovs-appctl"))
        return r == HOST_ROLE_COMPUTE;
    if (equal_ci(tool, "rabbitmqctl") || equal_ci(tool, "mysql") || equal_ci(tool, "mariadb"))
        return r == HOST_ROLE_CONTROL;
    if (equal_ci(tool, "virsh"))
        return r == HOST_ROLE_COMPUTE;
    if (equal_ci(tool, "ethtool") || equal_ci(tool, "devlink") || equal_ci(tool, "perf") ||
        equal_ci(tool, "bridge") || equal_ci(tool, "lldpctl"))
        return r == HOST_ROLE_COMPUTE || r == HOST_ROLE_STORAGE;
    if (equal_ci(tool, "ceph") || equal_ci(tool, "rbd"))
        return r == HOST_ROLE_STORAGE;
    if (equal_ci(tool, "switch"))
        return r == HOST_ROLE_SWITCH;
    /* Unknown utilities stay available so scenario-specific helpers do not get
       accidentally blocked. Restricted infrastructure tools are explicit above. */
    return 1;
}

const char *host_tool_path(const char *tool) {
    if (!tool || !*tool)
        return NULL;
    if (equal_ci(tool, "openstack"))
        return "/usr/bin/openstack";
    if (equal_ci(tool, "juju"))
        return "/snap/bin/juju";
    if (equal_ci(tool, "ovn-nbctl") || equal_ci(tool, "ovn-sbctl") ||
        equal_ci(tool, "ovn-appctl") || equal_ci(tool, "ovn-trace") ||
        equal_ci(tool, "ovn-controller"))
        return "/usr/bin/";
    if (equal_ci(tool, "ovs-vsctl") || equal_ci(tool, "ovs-ofctl") || equal_ci(tool, "ovs-appctl"))
        return "/usr/bin/";
    if (equal_ci(tool, "rabbitmqctl"))
        return "/usr/sbin/rabbitmqctl";
    if (equal_ci(tool, "virsh"))
        return "/usr/bin/virsh";
    if (equal_ci(tool, "ceph") || equal_ci(tool, "rbd"))
        return "/usr/bin/";
    if (equal_ci(tool, "ethtool") || equal_ci(tool, "devlink") || equal_ci(tool, "perf"))
        return "/usr/sbin/";
    if (equal_ci(tool, "lldpctl"))
        return "/usr/bin/lldpctl";
    if (in_list(tool, common_tools))
        return "/usr/bin/";
    if (equal_ci(tool, "ninja-role"))
        return "/usr/local/bin/ninja-role";
    return NULL;
}

static const char *jump_services[] = {"ssh", "systemd-resolved", NULL};
static const char *control_services[] = {"apache2",
                                         "keystone",
                                         "nova-api",
                                         "nova-scheduler",
                                         "nova-conductor",
                                         "neutron-server",
                                         "rabbitmq-server",
                                         "ovn-central",
                                         "ovn-northd",
                                         "ovsdb-server-nb",
                                         "ovsdb-server-sb",
                                         "mariadb",
                                         "ssh",
                                         NULL};
static const char *compute_services[] = {"nova-compute",
                                         "libvirtd",
                                         "openvswitch-switch",
                                         "ovn-controller",
                                         "neutron-ovn-metadata-agent",
                                         "ssh",
                                         NULL};
static const char *storage_services[] = {"ceph-osd", "ceph-mon", "ceph-mgr", "ssh", NULL};
static const char *guest_services[] = {
    "systemd-networkd", "systemd-resolved", "cloud-init", "ssh", NULL};

static const char *const *services_for_role(HostRole r) {
    switch (r) {
    case HOST_ROLE_JUMP:
        return jump_services;
    case HOST_ROLE_CONTROL:
        return control_services;
    case HOST_ROLE_COMPUTE:
        return compute_services;
    case HOST_ROLE_STORAGE:
        return storage_services;
    case HOST_ROLE_GUEST:
        return guest_services;
    default:
        return NULL;
    }
}

static void normalize_unit(const char *src, char *dst, size_t cap) {
    size_t o = 0;
    if (!src || cap < 2) {
        if (cap)
            dst[0] = 0;
        return;
    }
    while (*src && isspace((unsigned char)*src))
        src++;
    while (*src && !isspace((unsigned char)*src) && *src != '|' && o + 1 < cap)
        dst[o++] = *src++;
    dst[o] = 0;
    size_t n = strlen(dst);
    const char *suf = ".service";
    size_t sn = strlen(suf);
    if (n > sn && equal_ci(dst + n - sn, suf))
        dst[n - sn] = 0;
}

int host_service_available(const char *host, const char *unit) {
    char norm[64];
    normalize_unit(unit, norm, sizeof(norm));
    if (!norm[0])
        return 0;
    const char *const *list = services_for_role(host_role(host));
    if (!list)
        return 0;
    for (int i = 0; list[i]; i++)
        if (equal_ci(norm, list[i]))
            return 1;
    return 0;
}

size_t host_services(const char *host, const char **out, size_t cap) {
    const char *const *list = services_for_role(host_role(host));
    size_t n = 0;
    if (!list)
        return 0;
    for (int i = 0; list[i] && n < cap; i++)
        out[n++] = list[i];
    return n;
}

size_t host_tools(const char *host, const char **out, size_t cap) {
    static const char *jump[] = {
        "openstack", "juju", "ssh", "ping", "curl", "dig", "journalctl", "systemctl", NULL};
    static const char *ctrl[] = {
        "ovn-nbctl", "ovn-sbctl", "ovn-appctl", "rabbitmqctl", "journalctl", "systemctl", NULL};
    static const char *cmp[] = {"ovs-vsctl",
                                "ovs-ofctl",
                                "ovs-appctl",
                                "ovn-appctl",
                                "ovn-controller",
                                "virsh",
                                "ethtool",
                                "lldpctl",
                                "devlink",
                                "perf",
                                "journalctl",
                                "systemctl",
                                NULL};
    static const char *stor[] = {
        "ceph", "rbd", "ethtool", "lldpctl", "journalctl", "systemctl", NULL};
    static const char *guest[] = {
        "ip", "ping", "curl", "resolvectl", "journalctl", "systemctl", NULL};
    static const char *sw[] = {"switch", NULL};
    const char *const *list = NULL;
    switch (host_role(host)) {
    case HOST_ROLE_JUMP:
        list = jump;
        break;
    case HOST_ROLE_CONTROL:
        list = ctrl;
        break;
    case HOST_ROLE_COMPUTE:
        list = cmp;
        break;
    case HOST_ROLE_STORAGE:
        list = stor;
        break;
    case HOST_ROLE_GUEST:
        list = guest;
        break;
    case HOST_ROLE_SWITCH:
        list = sw;
        break;
    default:
        break;
    }
    size_t n = 0;
    if (!list)
        return 0;
    for (int i = 0; list[i] && n < cap; i++)
        out[n++] = list[i];
    return n;
}
