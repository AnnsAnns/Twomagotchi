#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "fmt.h"
#include "kernel_defines.h"
#include "luid.h"
#include "msg.h"
#include "mutex.h"
#include "random.h"
#include "shell.h"
#include "thread.h"
#include "time_units.h"
#include "uri_parser.h"
#include "ztimer.h"

#include "net/gnrc/ipv6/nib/ft.h"
#include "net/gnrc/ipv6/nib/pl.h"
#include "net/gnrc/netif.h"
#include "net/ipv6/addr.h"
#include "net/sock/udp.h"
#include "net/sock/util.h"
#include "net/unicoap.h"

#include "rd.h"

#define RD_STACKSIZE            (THREAD_STACKSIZE_DEFAULT + 1024)
#define RD_PRIO                 (THREAD_PRIORITY_MAIN - 1)

#define RD_URI_MAX              (64U)
#define RD_OPT_BUF_SIZE         (192U)
#define RD_PAYLOAD_BUF_SIZE     (256U)
#define RD_MCAST_BUF_SIZE       (256U)

#define RD_STARTUP_WAIT_MAX_S   (10U)
#define RD_MCAST_TIMEOUT_US     (2U * US_PER_SEC)
#define RD_RETRY_INTERVAL_MS    (15U * MS_PER_SEC)
#define RD_UPDATE_INTERVAL_MS   (CONFIG_CORD_UPDATE_INTERVAL * MS_PER_SEC)

#define RD_MSG_UPDATE           (0xe537)
#define RD_MSG_RETRY            (0xe538)

/* All CoAP Nodes multicast addresses (RFC 7252 Section 12.8 / RFC 9176 Section 4.1) */
static const ipv6_addr_t _all_coap_link_local = {
    .u8 = { 0xff, 0x02, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xfd }
};
static const ipv6_addr_t _all_coap_site_local = {
    .u8 = { 0xff, 0x05, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xfd }
};

#ifdef CONFIG_CORD_EP
#define RD_EP_BUFSIZE           (sizeof(CONFIG_CORD_EP))
#else
#define RD_EP_BUFSIZE           (sizeof(CORD_EP_PREFIX) + CORD_EP_SUFFIX_LEN)
#endif

static char _ep_name[RD_EP_BUFSIZE];
static char _rd_regif[RD_URI_MAX];
static char _rd_loc[RD_URI_MAX];
static unicoap_endpoint_t _rd_remote;

static mutex_t _rd_mutex = MUTEX_INIT;
static uint8_t _req_opt_buf[RD_OPT_BUF_SIZE];
static unicoap_options_t _req_options;
static char _payload_buf[RD_PAYLOAD_BUF_SIZE];
static uint8_t _mcast_buf[RD_MCAST_BUF_SIZE];

static char _rd_stack[RD_STACKSIZE];
static ztimer_t _rd_timer;
static kernel_pid_t _rd_pid = KERNEL_PID_UNDEF;
static msg_t _rd_timer_msg;
static rd_event_cb_t _event_cb;

static void _notify(rd_event_t event)
{
    if (_event_cb) {
        _event_cb(event);
    }
}

static void _schedule_timer(uint16_t msg_type, uint32_t delay_ms)
{
    if (_rd_pid == KERNEL_PID_UNDEF) {
        return;
    }
    ztimer_remove(ZTIMER_MSEC, &_rd_timer);
    _rd_timer_msg.type = msg_type;
    ztimer_set_msg(ZTIMER_MSEC, &_rd_timer, delay_ms, &_rd_timer_msg, _rd_pid);
}

static void _signal_state(bool registered)
{
    if (registered) {
        _schedule_timer(RD_MSG_UPDATE, RD_UPDATE_INTERVAL_MS);
        _notify(RD_EVENT_REGISTERED);
    }
    else {
        _schedule_timer(RD_MSG_RETRY, RD_RETRY_INTERVAL_MS);
        _notify(RD_EVENT_DEREGISTERED);
    }
}

static void _init_ep_name(void)
{
    if (_ep_name[0] != '\0') {
        return;
    }
#ifdef CONFIG_CORD_EP
    memcpy(_ep_name, CONFIG_CORD_EP, RD_EP_BUFSIZE);
#else
    uint8_t luid[CORD_EP_SUFFIX_LEN / 2];
    size_t prefix_len = sizeof(CORD_EP_PREFIX) - 1;

    if (prefix_len > 0) {
        memcpy(_ep_name, CORD_EP_PREFIX, prefix_len);
    }
    luid_get(luid, sizeof(luid));
    fmt_bytes_hex(&_ep_name[prefix_len], luid, sizeof(luid));
    _ep_name[RD_EP_BUFSIZE - 1] = '\0';
#endif
}

const char *rd_get_ep(void)
{
    _init_ep_name();
    return _ep_name;
}

void rd_set_event_cb(rd_event_cb_t cb)
{
    _event_cb = cb;
}

/*
 * Parse a CoRE Link Format payload (RFC 6690) to extract the RD registration
 * interface URI (e.g. "</rd>;rt=\"core.rd\"" -> "/rd").
 * Prefers a link carrying rt="core.rd" or rt=core.rd, falling back to the
 * first <...> link if none carry an explicit rt parameter.
 */
static int _parse_regif(const char *payload, size_t payload_len,
                        char *regif, size_t maxlen)
{
    const char *p = payload;
    const char *limit = payload + payload_len;
    const char *fallback_start = NULL;
    size_t fallback_len = 0;

    while (p < limit) {
        while ((p < limit) && (*p != '<')) {
            p++;
        }
        if (p >= limit) {
            break;
        }
        const char *uri_start = ++p;
        while ((p < limit) && (*p != '>')) {
            p++;
        }
        if (p >= limit) {
            break;
        }
        size_t uri_len = (size_t)(p - uri_start);
        p++;

        /* Scan attributes until the next link separator ',' */
        const char *attr_start = p;
        while ((p < limit) && (*p != ',')) {
            p++;
        }
        size_t attr_len = (size_t)(p - attr_start);

        if ((uri_len > 0) && (uri_len < maxlen)) {
            if (fallback_start == NULL) {
                fallback_start = uri_start;
                fallback_len = uri_len;
            }
            /* Check for rt="core.rd" or rt=core.rd in this link's attributes */
            for (size_t i = 0; i + 10 <= attr_len; i++) {
                if ((memcmp(&attr_start[i], "rt=\"core.rd\"", 12) == 0 &&
                     i + 12 <= attr_len) ||
                    (memcmp(&attr_start[i], "rt=core.rd", 10) == 0 &&
                     (i + 10 == attr_len || attr_start[i + 10] == ';'))) {
                    memcpy(regif, uri_start, uri_len);
                    regif[uri_len] = '\0';
                    return RD_OK;
                }
            }
        }
    }

    if (fallback_start != NULL) {
        memcpy(regif, fallback_start, fallback_len);
        regif[fallback_len] = '\0';
        return RD_OK;
    }

    return RD_NORD;
}

/* Return true and write a valid (non-tentative) global IPv6 address if one exists. */
static bool _get_valid_global_ipv6(ipv6_addr_t *out)
{
    gnrc_netif_t *netif = NULL;

    while ((netif = gnrc_netif_iter(netif)) != NULL) {
        gnrc_netif_acquire(netif);
        for (unsigned i = 0; i < CONFIG_GNRC_NETIF_IPV6_ADDRS_NUMOF; i++) {
            if (gnrc_netif_ipv6_addr_get_state(netif, i) ==
                GNRC_NETIF_IPV6_ADDRS_FLAGS_STATE_VALID &&
                ipv6_addr_is_global(&netif->ipv6.addrs[i])) {
                if (out) {
                    *out = netif->ipv6.addrs[i];
                }
                gnrc_netif_release(netif);
                return true;
            }
        }
        gnrc_netif_release(netif);
    }
    return false;
}

/* --- Unicast discovery via unicoap --- */

typedef struct {
    char *regif;
    size_t maxlen;
} _discover_ctx_t;

static int _on_discover_resp(const unicoap_message_t *response,
                             const unicoap_aux_t *aux, int error, void *arg)
{
    (void)aux;
    _discover_ctx_t *ctx = arg;

    if (error < 0) {
        return (error == -ETIMEDOUT) ? RD_TIMEOUT : RD_ERR;
    }
    if (unicoap_response_get_status(response) != UNICOAP_STATUS_CONTENT) {
        return RD_NORD;
    }

    unicoap_content_format_t cf;
    if (response->options &&
        unicoap_options_get_content_format(response->options, &cf) >= 0 &&
        cf != UNICOAP_FORMAT_LINK) {
        return RD_NORD;
    }
    if (!response->payload || response->payload_size == 0) {
        return RD_NORD;
    }

    return _parse_regif((const char *)response->payload, response->payload_size,
                        ctx->regif, ctx->maxlen);
}

static int _add_uri_path(unicoap_options_t *options, const char *path)
{
    if ((path == NULL) || (path[0] == '\0')) {
        return 0;
    }

    const char *p = path;
    if (*p == '/') {
        p++;
    }
    if (*p == '\0') {
        return 0;
    }

    while (1) {
        const char *slash = strchr(p, '/');
        if (slash != NULL) {
            if (unicoap_options_add_uri_path_component(
                    options, p, (size_t)(slash - p)) < 0) {
                return -1;
            }
            p = slash + 1;
        }
        else {
            /* Preserve empty final segment for trailing '/' (e.g. /resourcedirectory/) */
            if (unicoap_options_add_uri_path_component(options, p,
                                                       strlen(p)) < 0) {
                return -1;
            }
            break;
        }
    }
    return 0;
}

static ssize_t _copy_location_path(const unicoap_options_t *options,
                                   char *buf, size_t cap)
{
    unicoap_options_iterator_t it;
    unicoap_options_iterator_init(&it, (unicoap_options_t *)options);

    size_t pos = 0;
    const uint8_t *comp = NULL;
    ssize_t len;

    while ((len = unicoap_options_get_next_by_number(
                &it, UNICOAP_OPTION_LOCATION_PATH, &comp)) >= 0) {
        if (pos + 1 + (size_t)len + 1 > cap) {
            return -ENOBUFS;
        }
        buf[pos++] = '/';
        if (len > 0) {
            memcpy(&buf[pos], comp, (size_t)len);
            pos += (size_t)len;
        }
    }
    buf[pos] = '\0';
    return (ssize_t)pos;
}

static int _discover_regif_locked(const unicoap_endpoint_t *remote,
                                  char *regif, size_t maxlen)
{
    unicoap_options_init(&_req_options, _req_opt_buf, sizeof(_req_opt_buf));

    if (_add_uri_path(&_req_options, "/.well-known/core") < 0 ||
        unicoap_options_add_uri_query_string(&_req_options, "rt=core.rd") < 0) {
        return RD_ERR;
    }

    unicoap_message_t req;
    unicoap_request_init(&req, UNICOAP_METHOD_GET, NULL, 0);
    req.options = &_req_options;

    unicoap_endpoint_t ep = *remote;
    unicoap_destination_t dst = unicoap_destination_endpoint(&ep);
    _discover_ctx_t ctx = { .regif = regif, .maxlen = maxlen };
    unicoap_request_parameters_t params = {
        .callback_arg = &ctx,
        .timeout_ms = 3000,
    };

    return unicoap_send_request_sync(&req, &dst, _on_discover_resp, &params,
                                     UNICOAP_REQUEST_FLAG_RELIABLE);
}

int rd_discover_regif(const unicoap_endpoint_t *remote, char *regif, size_t maxlen)
{
    mutex_lock(&_rd_mutex);
    int res = _discover_regif_locked(remote, regif, maxlen);
    mutex_unlock(&_rd_mutex);
    return res;
}

/* --- Multicast RD discovery (RFC 9176 Section 4.1) --- */

/*
 * Parse a raw RFC 7252 CoAP response to our multicast GET /.well-known/core?rt=core.rd.
 * Returns RD_OK if the token matches, code is 2.05 Content, Content-Format is
 * application/link-format (if present), and a valid <regif> is extracted.
 */
static int _parse_mcast_coap_resp(const uint8_t *buf, size_t len,
                                  const uint8_t token[4],
                                  char *regif, size_t maxlen)
{
    if (len < 8) {
        return RD_ERR;
    }
    uint8_t ver = (buf[0] >> 6) & 0x03;
    uint8_t tkl = buf[0] & 0x0f;
    uint8_t code = buf[1];

    if ((ver != 1) || (tkl != 4) || (code != 0x45)) { /* 2.05 Content */
        return RD_ERR;
    }
    if (memcmp(&buf[4], token, 4) != 0) {
        return RD_ERR;
    }

    size_t pos = 4 + tkl;
    uint16_t opt_num = 0;
    bool has_cf = false;
    uint16_t cf = 0;

    while (pos < len) {
        if (buf[pos] == 0xff) {
            pos++;
            break;
        }
        uint16_t delta = (buf[pos] >> 4) & 0x0f;
        uint16_t opt_len = buf[pos] & 0x0f;
        pos++;

        if (delta == 13) {
            if (pos >= len) {
                return RD_ERR;
            }
            delta = buf[pos++] + 13;
        }
        else if (delta == 14) {
            if (pos + 2 > len) {
                return RD_ERR;
            }
            delta = ((uint16_t)buf[pos] << 8 | buf[pos + 1]) + 269;
            pos += 2;
        }
        else if (delta == 15) {
            return RD_ERR;
        }

        if (opt_len == 13) {
            if (pos >= len) {
                return RD_ERR;
            }
            opt_len = buf[pos++] + 13;
        }
        else if (opt_len == 14) {
            if (pos + 2 > len) {
                return RD_ERR;
            }
            opt_len = ((uint16_t)buf[pos] << 8 | buf[pos + 1]) + 269;
            pos += 2;
        }
        else if (opt_len == 15) {
            return RD_ERR;
        }

        if (pos + opt_len > len) {
            return RD_ERR;
        }
        opt_num += delta;

        if ((opt_num == UNICOAP_OPTION_CONTENT_FORMAT) && (opt_len <= 2)) {
            cf = 0;
            for (uint16_t i = 0; i < opt_len; i++) {
                cf = (uint16_t)((cf << 8) | buf[pos + i]);
            }
            has_cf = true;
        }
        pos += opt_len;
    }

    if (pos >= len) {
        return RD_NORD;
    }
    if (has_cf && (cf != UNICOAP_FORMAT_LINK)) {
        return RD_NORD;
    }

    return _parse_regif((const char *)&buf[pos], len - pos, regif, maxlen);
}

static int _discover_multicast_group(const ipv6_addr_t *group, uint16_t netif_id,
                                     unicoap_endpoint_t *remote_out,
                                     char *regif, size_t maxlen)
{
    sock_udp_t sock;
    sock_udp_ep_t local = {
        .family = AF_INET6,
        .netif = SOCK_ADDR_ANY_NETIF,
        .port = 0,
    };

    if (sock_udp_create(&sock, &local, NULL, 0) < 0) {
        return RD_ERR;
    }

    /* Build RFC 7252 NON GET /.well-known/core?rt=core.rd (36 bytes) */
    uint32_t mid = random_uint32();
    uint32_t tok_val = random_uint32();
    uint8_t token[4];
    memcpy(token, &tok_val, sizeof(token));

    uint8_t req[36] = {
        0x54, 0x01,                                         /* Ver=1, NON, TKL=4; GET */
        (uint8_t)(mid >> 8), (uint8_t)(mid & 0xff),         /* Message ID */
        token[0], token[1], token[2], token[3],             /* Token */
        0xbb, '.', 'w', 'e', 'l', 'l', '-', 'k', 'n', 'o', 'w', 'n',
        0x04, 'c', 'o', 'r', 'e',
        0x4a, 'r', 't', '=', 'c', 'o', 'r', 'e', '.', 'r', 'd',
    };

    sock_udp_ep_t mcast = {
        .family = AF_INET6,
        .netif = netif_id,
        .port = UNICOAP_DEFAULT_COAP_PORT,
    };
    memcpy(mcast.addr.ipv6, group->u8, sizeof(mcast.addr.ipv6));

    int res = RD_TIMEOUT;
    if (sock_udp_send(&sock, req, sizeof(req), &mcast) < 0) {
        res = RD_ERR;
        goto out;
    }

    uint32_t deadline = ztimer_now(ZTIMER_MSEC) + (RD_MCAST_TIMEOUT_US / US_PER_MS);
    while (1) {
        uint32_t now = ztimer_now(ZTIMER_MSEC);
        if ((int32_t)(deadline - now) <= 0) {
            break;
        }
        uint32_t remaining_us = (deadline - now) * US_PER_MS;
        sock_udp_ep_t responder = { 0 };

        ssize_t n = sock_udp_recv(&sock, _mcast_buf, sizeof(_mcast_buf),
                                  remaining_us, &responder);
        if (n <= 0) {
            break;
        }

        if (_parse_mcast_coap_resp(_mcast_buf, (size_t)n, token,
                                   regif, maxlen) == RD_OK) {
            if ((responder.netif == SOCK_ADDR_ANY_NETIF) &&
                (gnrc_netif_numof() == 1)) {
                responder.netif = (uint16_t)gnrc_netif_iter(NULL)->pid;
            }
            memset(remote_out, 0, sizeof(*remote_out));
            remote_out->proto = UNICOAP_PROTO_UDP;
            remote_out->udp_ep = responder;
            res = RD_OK;
            break;
        }
    }

out:
    sock_udp_close(&sock);
    return res;
}

static int _discover_default_router(unicoap_endpoint_t *remote_out,
                                    char *regif, size_t maxlen)
{
    void *state = NULL;
    gnrc_ipv6_nib_ft_t fte;

    while (gnrc_ipv6_nib_ft_iter(NULL, 0, &state, &fte)) {
        if ((fte.dst_len != 0) || ipv6_addr_is_unspecified(&fte.next_hop)) {
            continue;
        }

        unicoap_endpoint_t router = {
            .proto = UNICOAP_PROTO_UDP,
            .udp_ep = {
                .family = AF_INET6,
                .netif = fte.iface,
                .port = UNICOAP_DEFAULT_COAP_PORT,
            },
        };
        memcpy(router.udp_ep.addr.ipv6, fte.next_hop.u8,
               sizeof(router.udp_ep.addr.ipv6));

        if (_discover_regif_locked(&router, regif, maxlen) == RD_OK) {
            *remote_out = router;
            return RD_OK;
        }
    }

    return RD_NORD;
}

static int _discover_prefix_router(unicoap_endpoint_t *remote_out,
                                   char *regif, size_t maxlen)
{
    void *state = NULL;
    gnrc_ipv6_nib_pl_t ple;

    while (gnrc_ipv6_nib_pl_iter(0, &state, &ple)) {
        if ((ple.pfx_len == 0) || (ple.pfx_len >= 128) ||
            !ipv6_addr_is_global(&ple.pfx)) {
            continue;
        }

        /* Derive <advertised-prefix>::1 from the RA prefix list (no hardcoded IP) */
        ipv6_addr_t addr = IPV6_ADDR_UNSPECIFIED;
        ipv6_addr_init_prefix(&addr, &ple.pfx, ple.pfx_len);
        addr.u8[15] = 1;

        unicoap_endpoint_t candidate = {
            .proto = UNICOAP_PROTO_UDP,
            .udp_ep = {
                .family = AF_INET6,
                .netif = ple.iface,
                .port = UNICOAP_DEFAULT_COAP_PORT,
            },
        };
        memcpy(candidate.udp_ep.addr.ipv6, addr.u8,
               sizeof(candidate.udp_ep.addr.ipv6));

        if (_discover_regif_locked(&candidate, regif, maxlen) == RD_OK) {
            *remote_out = candidate;
            return RD_OK;
        }
    }
    return RD_NORD;
}

static int _discover_locked(unicoap_endpoint_t *remote_out,
                            char *regif, size_t maxlen)
{
    gnrc_netif_t *netif = gnrc_netif_iter(NULL);
    uint16_t iface_id = netif ? (uint16_t)netif->pid : SOCK_ADDR_ANY_NETIF;

    /* 1. Site-local All CoAP Nodes multicast (ff05::fd) first so RDs reply
     *    from their global IPv6 address when available. */
    if (_get_valid_global_ipv6(NULL) &&
        _discover_multicast_group(&_all_coap_site_local, iface_id,
                                  remote_out, regif, maxlen) == RD_OK) {
        return RD_OK;
    }

    /* 2. Link-local All CoAP Nodes multicast (ff02::fd) on each interface */
    netif = NULL;
    while ((netif = gnrc_netif_iter(netif)) != NULL) {
        if (_discover_multicast_group(&_all_coap_link_local,
                                      (uint16_t)netif->pid,
                                      remote_out, regif, maxlen) == RD_OK) {
            /* If the RD replied on a link-local address while we have a global
             * prefix, prefer the router's global address (<prefix>::1) if it
             * also hosts the RD. */
            if (ipv6_addr_is_link_local(
                    (const ipv6_addr_t *)remote_out->udp_ep.addr.ipv6) &&
                _get_valid_global_ipv6(NULL)) {
                unicoap_endpoint_t global_rd;
                char global_regif[RD_URI_MAX];
                if (_discover_prefix_router(&global_rd, global_regif,
                                            sizeof(global_regif)) == RD_OK) {
                    *remote_out = global_rd;
                    size_t len = strlen(global_regif);
                    if (len < maxlen) {
                        memcpy(regif, global_regif, len + 1);
                    }
                }
            }
            return RD_OK;
        }
    }

    /* 3. Fallback: probe global border-router address (<prefix>::1) from RA
     *    prefix list, then link-local default router(s) from NIB FT. */
    if (_get_valid_global_ipv6(NULL) &&
        _discover_prefix_router(remote_out, regif, maxlen) == RD_OK) {
        return RD_OK;
    }
    return _discover_default_router(remote_out, regif, maxlen);
}

int rd_discover(unicoap_endpoint_t *remote, char *regif, size_t maxlen)
{
    mutex_lock(&_rd_mutex);
    int res = _discover_locked(remote, regif, maxlen);
    mutex_unlock(&_rd_mutex);
    return res;
}

/* --- Registration, update, and removal (RFC 9176 Section 5) --- */

static int _on_register_resp(const unicoap_message_t *response,
                             const unicoap_aux_t *aux, int error, void *arg)
{
    (void)arg;

    if (error < 0) {
        printf("rd: register error: %d\n", error);
        return (error == -ETIMEDOUT) ? RD_TIMEOUT : RD_ERR;
    }
    unicoap_status_t status = unicoap_response_get_status(response);
    if (status != UNICOAP_STATUS_CREATED) {
        printf("rd: register rejected: %s", unicoap_string_from_status(status));
        if (response->payload && response->payload_size > 0) {
            printf(" (%.*s)", (int)response->payload_size,
                   (const char *)response->payload);
        }
        printf("\n");
        return RD_ERR;
    }
    if (!response->options) {
        return RD_ERR;
    }

    ssize_t len = _copy_location_path(response->options, _rd_loc, sizeof(_rd_loc));
    if (len <= 0) {
        _rd_loc[0] = '\0';
        return (len == -ENOBUFS) ? RD_OVERFLOW : RD_ERR;
    }

    if (aux && aux->remote) {
        _rd_remote = *aux->remote;
    }
    return RD_OK;
}

static int _on_update_resp(const unicoap_message_t *response,
                           const unicoap_aux_t *aux, int error, void *arg)
{
    (void)aux;
    (void)arg;

    if (error < 0) {
        return (error == -ETIMEDOUT) ? RD_TIMEOUT : RD_ERR;
    }
    return (unicoap_response_get_status(response) == UNICOAP_STATUS_CHANGED)
           ? RD_OK : RD_ERR;
}

static int _on_remove_resp(const unicoap_message_t *response,
                           const unicoap_aux_t *aux, int error, void *arg)
{
    (void)aux;
    (void)arg;

    if (error < 0) {
        return (error == -ETIMEDOUT) ? RD_TIMEOUT : RD_ERR;
    }
    return (unicoap_response_get_status(response) == UNICOAP_STATUS_DELETED)
           ? RD_OK : RD_ERR;
}

static int _register_locked(const unicoap_endpoint_t *remote, const char *regif)
{
    _init_ep_name();

    if ((regif == NULL) || (regif[0] == '\0')) {
        int res = _discover_regif_locked(remote, _rd_regif, sizeof(_rd_regif));
        if (res != RD_OK) {
            _rd_loc[0] = '\0';
            return res;
        }
    }
    else {
        size_t regif_len = strlen(regif);
        if (regif_len >= sizeof(_rd_regif)) {
            return RD_OVERFLOW;
        }
        memcpy(_rd_regif, regif, regif_len + 1);
    }

    unicoap_options_init(&_req_options, _req_opt_buf, sizeof(_req_opt_buf));
    if (_add_uri_path(&_req_options, _rd_regif) < 0 ||
        unicoap_options_set_content_format(&_req_options, UNICOAP_FORMAT_LINK) < 0) {
        return RD_ERR;
    }

    char qbuf[64];
    snprintf(qbuf, sizeof(qbuf), "ep=%s", _ep_name);
    if (unicoap_options_add_uri_query_string(&_req_options, qbuf) < 0) {
        return RD_ERR;
    }

#if CONFIG_CORD_LT
    snprintf(qbuf, sizeof(qbuf), "lt=%lu", (unsigned long)CONFIG_CORD_LT);
    if (unicoap_options_add_uri_query_string(&_req_options, qbuf) < 0) {
        return RD_ERR;
    }
#endif

    /*
     * If registering via a link-local RD address while we hold a valid global
     * IPv6 address, advertise our global base URI (RFC 9176 Section 5.1).
     */
    ipv6_addr_t global_addr;
    if (ipv6_addr_is_link_local((const ipv6_addr_t *)remote->udp_ep.addr.ipv6) &&
        _get_valid_global_ipv6(&global_addr)) {
        char addr_str[IPV6_ADDR_MAX_STR_LEN];
        ipv6_addr_to_str(addr_str, &global_addr, sizeof(addr_str));
        snprintf(qbuf, sizeof(qbuf), "base=coap://[%s]", addr_str);
        if (unicoap_options_add_uri_query_string(&_req_options, qbuf) < 0) {
            return RD_ERR;
        }
    }

    ssize_t link_len = unicoap_resource_core_link_format_build(
        _payload_buf, sizeof(_payload_buf), UNICOAP_PROTO_UDP);
    if (link_len < 0) {
        return RD_ERR;
    }

    unicoap_message_t req;
    unicoap_request_init(&req, UNICOAP_METHOD_POST,
                         (uint8_t *)_payload_buf, (size_t)link_len);
    req.options = &_req_options;

    unicoap_endpoint_t ep = *remote;
    unicoap_destination_t dst = unicoap_destination_endpoint(&ep);
    unicoap_request_parameters_t params = { .timeout_ms = 5000 };

    _rd_remote = *remote;
    int res = unicoap_send_request_sync(&req, &dst, _on_register_resp, &params,
                                        UNICOAP_REQUEST_FLAG_RELIABLE);
    if (res != RD_OK) {
        _rd_loc[0] = '\0';
    }
    return res;
}

int rd_register(const unicoap_endpoint_t *remote, const char *regif)
{
    mutex_lock(&_rd_mutex);
    int res = _register_locked(remote, regif);
    mutex_unlock(&_rd_mutex);

    if (res == RD_OK) {
        _signal_state(true);
    }
    return res;
}

static int _update_locked(void)
{
    if (_rd_loc[0] == '\0') {
        return RD_NORD;
    }

    unicoap_options_init(&_req_options, _req_opt_buf, sizeof(_req_opt_buf));
    if (_add_uri_path(&_req_options, _rd_loc) < 0) {
        return RD_ERR;
    }

    unicoap_message_t req;
    unicoap_request_init(&req, UNICOAP_METHOD_POST, NULL, 0);
    req.options = &_req_options;

    unicoap_endpoint_t ep = _rd_remote;
    unicoap_destination_t dst = unicoap_destination_endpoint(&ep);
    unicoap_request_parameters_t params = { .timeout_ms = 5000 };

    int res = unicoap_send_request_sync(&req, &dst, _on_update_resp, &params,
                                        UNICOAP_REQUEST_FLAG_RELIABLE);
    if (res != RD_OK) {
        _rd_loc[0] = '\0';
    }
    return res;
}

int rd_update(void)
{
    mutex_lock(&_rd_mutex);
    int res = _update_locked();
    mutex_unlock(&_rd_mutex);

    if (res == RD_OK) {
        _schedule_timer(RD_MSG_UPDATE, RD_UPDATE_INTERVAL_MS);
        _notify(RD_EVENT_UPDATED);
    }
    else if (res != RD_NORD) {
        _signal_state(false);
    }
    return res;
}

int rd_remove(void)
{
    mutex_lock(&_rd_mutex);
    if (_rd_loc[0] == '\0') {
        mutex_unlock(&_rd_mutex);
        return RD_NORD;
    }

    unicoap_options_init(&_req_options, _req_opt_buf, sizeof(_req_opt_buf));
    _add_uri_path(&_req_options, _rd_loc);

    unicoap_message_t req;
    unicoap_request_init(&req, UNICOAP_METHOD_DELETE, NULL, 0);
    req.options = &_req_options;

    unicoap_endpoint_t ep = _rd_remote;
    unicoap_destination_t dst = unicoap_destination_endpoint(&ep);
    unicoap_request_parameters_t params = { .timeout_ms = 3000 };

    unicoap_send_request_sync(&req, &dst, _on_remove_resp, &params,
                              UNICOAP_REQUEST_FLAG_RELIABLE);
    _rd_loc[0] = '\0';
    mutex_unlock(&_rd_mutex);

    ztimer_remove(ZTIMER_MSEC, &_rd_timer);
    _notify(RD_EVENT_DEREGISTERED);
    return RD_OK;
}

void rd_dump_status(void)
{
    _init_ep_name();
    puts("CoAP RD connection status:");

    mutex_lock(&_rd_mutex);
    if (_rd_loc[0] == '\0') {
        mutex_unlock(&_rd_mutex);
        puts("  --- not registered with any RD ---");
        return;
    }

    char addr[IPV6_ADDR_MAX_STR_LEN];
    ipv6_addr_to_str(addr, (const ipv6_addr_t *)_rd_remote.udp_ep.addr.ipv6,
                     sizeof(addr));
    uint16_t port = _rd_remote.udp_ep.port;
    char regif[RD_URI_MAX];
    char loc[RD_URI_MAX];
    memcpy(regif, _rd_regif, sizeof(regif));
    memcpy(loc, _rd_loc, sizeof(loc));
    mutex_unlock(&_rd_mutex);

    printf("RD address: coap://[%s]:%u\n", addr, (unsigned)port);
    printf("   ep name: %s\n", _ep_name);
    printf("  lifetime: %lus\n", (unsigned long)CONFIG_CORD_LT);
    printf("    reg if: %s\n", regif);
    printf("  location: %s\n", loc);
}

/* --- Standalone background thread (auto-discovery + periodic refresh) --- */

static int _discover_and_register(void)
{
    unicoap_endpoint_t remote;
    char regif[RD_URI_MAX];

    mutex_lock(&_rd_mutex);
    int res = _discover_locked(&remote, regif, sizeof(regif));
    if (res == RD_OK) {
        res = _register_locked(&remote, regif);
    }
    mutex_unlock(&_rd_mutex);

    if (res == RD_OK) {
        _signal_state(true);
    }
    return res;
}

static void *_rd_thread(void *arg)
{
    (void)arg;
    msg_t msg_q[4];
    msg_init_queue(msg_q, ARRAY_SIZE(msg_q));
    _rd_pid = thread_getpid();

    /* Wait briefly for SLAAC / DAD so our global IPv6 address becomes valid */
    for (unsigned i = 0; i < RD_STARTUP_WAIT_MAX_S; i++) {
        if (_get_valid_global_ipv6(NULL)) {
            break;
        }
        ztimer_sleep(ZTIMER_MSEC, MS_PER_SEC);
    }

    /* Attempt automatic RD discovery and registration on startup */
    if (_discover_and_register() != RD_OK) {
        _schedule_timer(RD_MSG_RETRY, RD_RETRY_INTERVAL_MS);
    }

    while (1) {
        msg_t in;
        msg_receive(&in);

        if (in.type == RD_MSG_UPDATE) {
            rd_update();
        }
        else if (in.type == RD_MSG_RETRY) {
            if (_rd_loc[0] == '\0') {
                if (_discover_and_register() != RD_OK) {
                    _schedule_timer(RD_MSG_RETRY, RD_RETRY_INTERVAL_MS);
                }
            }
        }
    }

    return NULL;
}

void rd_start(void)
{
    _init_ep_name();
    thread_create(_rd_stack, sizeof(_rd_stack), RD_PRIO, 0,
                  _rd_thread, NULL, "cord_ep");
}

/* --- Interactive shell command (mirrors RIOT's cord_ep shell command) --- */

static int _parse_coap_uri(const char *uri, unicoap_endpoint_t *ep,
                           char *path, size_t path_cap)
{
    uri_parser_result_t parsed;
    if (uri_parser_process_string(&parsed, uri) != 0) {
        return -1;
    }
    if ((parsed.scheme_len != 4) || (strncmp(parsed.scheme, "coap", 4) != 0)) {
        puts("error: only coap:// scheme is supported");
        return -1;
    }
    if (parsed.ipv6addr == NULL) {
        puts("error: only IPv6 addresses are supported");
        return -1;
    }

    memset(ep, 0, sizeof(*ep));
    ep->proto = UNICOAP_PROTO_UDP;
    ep->udp_ep.family = AF_INET6;
    ep->udp_ep.netif = SOCK_ADDR_ANY_NETIF;
    ep->udp_ep.port = parsed.port ? parsed.port : UNICOAP_DEFAULT_COAP_PORT;

    if (!ipv6_addr_from_buf((ipv6_addr_t *)ep->udp_ep.addr.ipv6,
                            parsed.ipv6addr, parsed.ipv6addr_len)) {
        puts("error: IPv6 address malformed");
        return -1;
    }
    if (ipv6_addr_is_link_local((const ipv6_addr_t *)ep->udp_ep.addr.ipv6) &&
        (gnrc_netif_numof() == 1)) {
        ep->udp_ep.netif = (uint16_t)gnrc_netif_iter(NULL)->pid;
    }

    if (parsed.path && (parsed.path_len > 0)) {
        if (parsed.path_len >= path_cap) {
            return -1;
        }
        memcpy(path, parsed.path, parsed.path_len);
        path[parsed.path_len] = '\0';
    }
    else {
        path[0] = '\0';
    }
    return 0;
}

static int _cord_ep_cmd(int argc, char **argv)
{
    if ((argc > 1) && (strcmp(argv[1], "register") == 0)) {
        int res;
        if (argc < 3) {
            puts("Auto-discovering RD and registering...");
            res = _discover_and_register();
        }
        else {
            unicoap_endpoint_t remote;
            char path[RD_URI_MAX];
            if (_parse_coap_uri(argv[2], &remote, path, sizeof(path)) < 0) {
                return 1;
            }
            puts("Registering with RD now...");
            res = rd_register(&remote, path[0] ? path : NULL);
        }

        if (res != RD_OK) {
            printf("failure: registration failed (%d)\n", res);
            return 1;
        }
        puts("registration successful\n");
        rd_dump_status();
    }
    else if ((argc > 1) && (strcmp(argv[1], "discover") == 0)) {
        unicoap_endpoint_t remote;
        char regif[RD_URI_MAX];
        int res;

        if (argc < 3) {
            puts("Auto-discovering RD (multicast + default router)...");
            res = rd_discover(&remote, regif, sizeof(regif));
            if (res == RD_OK) {
                char addr[IPV6_ADDR_MAX_STR_LEN];
                ipv6_addr_to_str(addr,
                                 (const ipv6_addr_t *)remote.udp_ep.addr.ipv6,
                                 sizeof(addr));
                printf("discovered RD at coap://[%s]:%u%s\n",
                       addr, (unsigned)remote.udp_ep.port, regif);
            }
            else {
                printf("error: no RD discovered (%d)\n", res);
                return 1;
            }
        }
        else {
            sock_udp_ep_t udp_ep = { 0 };
            ipv6_addr_t v6;
            if (ipv6_addr_from_str(&v6, argv[2]) != NULL) {
                udp_ep.family = AF_INET6;
                udp_ep.port = UNICOAP_DEFAULT_COAP_PORT;
                memcpy(udp_ep.addr.ipv6, v6.u8, sizeof(udp_ep.addr.ipv6));
            }
            else if (sock_udp_name2ep(&udp_ep, argv[2]) < 0) {
                puts("error: unable to parse address");
                return 1;
            }
            if ((udp_ep.netif == SOCK_ADDR_ANY_NETIF) &&
                (gnrc_netif_numof() == 1)) {
                udp_ep.netif = (uint16_t)gnrc_netif_iter(NULL)->pid;
            }
            udp_ep.family = AF_INET6;
            if (udp_ep.port == 0) {
                udp_ep.port = UNICOAP_DEFAULT_COAP_PORT;
            }
            memset(&remote, 0, sizeof(remote));
            remote.proto = UNICOAP_PROTO_UDP;
            remote.udp_ep = udp_ep;

            if (rd_discover_regif(&remote, regif, sizeof(regif)) == RD_OK) {
                printf("the registration interface is '%s'\n", regif);
            }
            else {
                puts("error: unable to discover registration interface");
                return 1;
            }
        }
    }
    else if ((argc > 1) && (strcmp(argv[1], "update") == 0)) {
        int res = rd_update();
        if (res == RD_OK) {
            puts("RD update successful");
        }
        else if (res == RD_NORD) {
            puts("error: not associated with any RD");
        }
        else if (res == RD_TIMEOUT) {
            puts("error: unable to reach RD - dropped association");
        }
        else {
            puts("error: RD update failed");
        }
    }
    else if ((argc > 1) && (strcmp(argv[1], "remove") == 0)) {
        int res = rd_remove();
        if (res == RD_OK) {
            puts("node successfully removed from RD");
        }
        else if (res == RD_NORD) {
            puts("error: not associated with any RD");
        }
        else {
            puts("error: unable to remove node from RD");
        }
    }
    else if ((argc > 1) && (strcmp(argv[1], "info") == 0)) {
        rd_dump_status();
    }
    else {
        printf("usage: %s <register [uri]|discover [addr]|update|remove|info>\n",
               argv[0]);
        return 1;
    }

    return 0;
}

SHELL_COMMAND(cord_ep, "Resource directory endpoint commands", _cord_ep_cmd);
