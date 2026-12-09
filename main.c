#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "net/netif.h"
#include "net/unicoap.h"

#if IS_USED(MODULE_DISPLAY)
#include "display.h"
#endif

#if IS_USED(MODULE_UNICOAP_DRIVER_DTLS)
#include "net/credman.h"
#include "net/dsm.h"
#include "net/sock/dtls/creds.h"
#include "unicoap_example_dtls.h"

#define EXAMPLE_DTLS_CREDENTIAL_TAG 42

static const uint8_t psk_id_0[] = PSK_DEFAULT_IDENTITY;
static const uint8_t psk_key_0[] = PSK_DEFAULT_KEY;
static const credman_credential_t credential = {
    .type = CREDMAN_TYPE_PSK,
    .tag = EXAMPLE_DTLS_CREDENTIAL_TAG,
    .params = {
        .psk = {
            .key = { .s = psk_key_0, .len = sizeof(psk_key_0) - 1, },
            .id = { .s = psk_id_0, .len = sizeof(psk_id_0) - 1, },
        }
    },
};
#endif /* IS_USED(MODULE_UNICOAP_DRIVER_DTLS) */

static int _handle_hello_request(unicoap_message_t *message,
                                 const unicoap_aux_t *aux,
                                 unicoap_request_context_t *ctx, void *arg)
{
    (void)aux;
    (void)arg;

    printf("app: %s /, %" PRIuSIZE " bytes\n",
           unicoap_string_from_method(message->method),
           unicoap_message_payload_get_size(message));

    unicoap_response_init_string(message, UNICOAP_STATUS_CONTENT,
                                 "Hello, World!");
    return unicoap_send_response(message, ctx);
}

UNICOAP_RESOURCE(hello) {
    .path = UNICOAP_PATH_ROOT,
    .flags = UNICOAP_RESOURCE_FLAG_RELIABLE,
    .methods = UNICOAP_METHODS(UNICOAP_METHOD_GET, UNICOAP_METHOD_PUT,
                               UNICOAP_METHOD_POST),
    .protocols = UNICOAP_PROTOCOLS(UNICOAP_PROTO_DTLS, UNICOAP_PROTO_UDP),
    .handler = _handle_hello_request,
    .handler_arg = NULL
};

#define GREETING_PREFIX "Hello, "
#define GREETING_SUFFIX "! Welcome to our itsy bitsy tiny CoAP server!"

static bool _is_valid_name(const char *name, size_t length)
{
    for (size_t i = 0; i < length; i++) {
        if (name[i] == 0) {
            return false;
        }
    }
    return true;
}

static int _handle_greeting_request(unicoap_message_t *message,
                                    const unicoap_aux_t *aux,
                                    unicoap_request_context_t *ctx, void *arg)
{
    (void)aux;
    (void)arg;

    printf("app: %s /greeting, %" PRIuSIZE " bytes\n",
           unicoap_string_from_method(message->method),
           unicoap_message_payload_get_size(message));

    const char *name = NULL;
    ssize_t res = unicoap_options_get_first_uri_query_by_name_string(
        message->options, "name", &name);

    if (res <= 0) {
        printf("app: no name provided: %" PRIdSIZE " (%s)\n",
               res, strerror(-res));
        return UNICOAP_STATUS_BAD_REQUEST;
    }

    if (res > 30 || !_is_valid_name(name, res)) {
        unicoap_response_init_string(message, UNICOAP_STATUS_BAD_REQUEST,
                                     "invalid 'name' query");
        return unicoap_send_response(message, ctx);
    }

    UNICOAP_OPTIONS_ALLOC(options, 2);

    if (unicoap_options_set_content_format(&options, UNICOAP_FORMAT_TEXT) < 0) {
        return UNICOAP_STATUS_INTERNAL_SERVER_ERROR;
    }

    message->options = &options;

    iolist_t list = {
        .iol_base = GREETING_PREFIX,
        .iol_len = sizeof(GREETING_PREFIX) - 1,
    };

    iolist_t suffix = {
        .iol_base = GREETING_SUFFIX,
        .iol_len = sizeof(GREETING_SUFFIX) - 1,
    };

    iolist_t name_chunk = {
        .iol_next = &suffix,
        .iol_base = (void *)name,
        .iol_len = res,
    };
    list.iol_next = &name_chunk;

    unicoap_message_payload_set_chunks(message, &list);
    unicoap_response_set_status(message, UNICOAP_STATUS_CONTENT);
    return unicoap_send_response(message, ctx);
}

UNICOAP_RESOURCE(greeting) {
    .path = UNICOAP_PATH("greeting"),
    .flags = UNICOAP_RESOURCE_FLAG_RELIABLE,
    .methods = UNICOAP_METHODS(UNICOAP_METHOD_GET),
    .handler = _handle_greeting_request,
    .handler_arg = NULL
};

static int _handle_ping_request(unicoap_message_t *message,
                                const unicoap_aux_t *aux,
                                unicoap_request_context_t *ctx, void *arg)
{
    (void)aux;
    (void)arg;

    printf("app: %s /ping\n", unicoap_string_from_method(message->method));

#if IS_USED(MODULE_DISPLAY)
    display_show_pinged();
#endif

    unicoap_response_init_string(message, UNICOAP_STATUS_CONTENT, "Pinged.");
    return unicoap_send_response(message, ctx);
}

UNICOAP_RESOURCE(ping) {
    .path = UNICOAP_PATH("ping"),
    .flags = UNICOAP_RESOURCE_FLAG_RELIABLE,
    .methods = UNICOAP_METHODS(UNICOAP_METHOD_GET, UNICOAP_METHOD_POST),
    .protocols = UNICOAP_PROTOCOLS(UNICOAP_PROTO_DTLS, UNICOAP_PROTO_UDP),
    .handler = _handle_ping_request,
    .handler_arg = NULL
};

int main(void)
{
#if IS_USED(MODULE_DISPLAY)
    /* ILI9341 and LVGL are initialized by auto_init_screen. */
    display_start();
#endif

#if !IS_USED(MODULE_AUTO_INIT_UNICOAP)
    if (unicoap_init() < 0) {
        printf("app: failed to initialize unicoap\n");
    }
#endif

#if IS_USED(MODULE_UNICOAP_DRIVER_UDP)
    sock_udp_t *udp_socket = unicoap_transport_udp_get_socket();
    assert(udp_socket);

    unicoap_endpoint_t udp_local = {
        .proto = UNICOAP_PROTO_UDP,
    };

    sock_udp_get_local(udp_socket, &udp_local.udp_ep);

    printf("app: listening at ");
    unicoap_print_endpoint(&udp_local);
    printf("\n");
#endif

#if IS_USED(MODULE_UNICOAP_DRIVER_DTLS)
    int res = credman_add(&credential);
    if (res < 0 && res != CREDMAN_EXIST) {
        printf("app: cannot add credential to system: %d\n", res);
        return 1;
    }

    sock_dtls_t *dtls_socket = unicoap_transport_dtls_get_socket();
    assert(dtls_socket);

    unicoap_endpoint_t dtls_local = {
        .proto = UNICOAP_PROTO_DTLS,
    };

    sock_udp_get_local(sock_dtls_get_udp_sock(dtls_socket),
                       &dtls_local.dtls_ep);

    printf("app: listening at ");
    unicoap_print_endpoint(&dtls_local);
    printf("\n");

    if ((res = sock_dtls_add_credential(dtls_socket,
                                        EXAMPLE_DTLS_CREDENTIAL_TAG)) < 0) {
        printf("app: cannot add credential to DTLS sock: %d\n", res);
        return 1;
    }

    printf("app: using credential: type=PSK id=%s key=%s\n",
           (char *)credential.params.psk.id.s,
           (char *)credential.params.psk.key.s);
#endif

    printf("app: interfaces have ipv6=[ ");
    netifs_print_ipv6(", ");
    printf(" ]\n");

#if !CONFIG_UNICOAP_CREATE_THREAD
    printf("app: running unicoap loop on main thread\n");
    unicoap_loop_run();
#endif

    return 0;
}
