#include <assert.h>
#include <stdio.h>

#include "msg.h"
#include "net/netif.h"
#include "net/unicoap.h"
#include "shell.h"

#if IS_USED(MODULE_DISPLAY)
#include "display.h"
#endif

#define MAIN_QUEUE_SIZE     (8)
static msg_t _main_msg_queue[MAIN_QUEUE_SIZE];

int main(void)
{
    /* Required by GNRC shell commands such as ping. */
    msg_init_queue(_main_msg_queue, MAIN_QUEUE_SIZE);
#if IS_USED(MODULE_DISPLAY)
    /* ILI9341 and LVGL are initialized by auto_init_screen. */
    display_start();
#endif

    sock_udp_t *udp_socket = unicoap_transport_udp_get_socket();
    assert(udp_socket);

    unicoap_endpoint_t udp_local = {
        .proto = UNICOAP_PROTO_UDP,
    };

    sock_udp_get_local(udp_socket, &udp_local.udp_ep);

    printf("app: listening at ");
    unicoap_print_endpoint(&udp_local);
    printf("\n");

    printf("app: interfaces have ipv6=[ ");
    netifs_print_ipv6(", ");
    printf(" ]\n");

    /* Buffer to store command line input */
    char buffer[SHELL_DEFAULT_BUFSIZE];

    /* Start the shell */
    shell_run(NULL, buffer, SHELL_DEFAULT_BUFSIZE);

    return 0;
}
