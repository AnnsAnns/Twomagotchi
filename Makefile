# name of your application
APPLICATION = twomagotchi

# If no BOARD is found in the environment, use this default:
BOARD ?= adafruit-feather-nrf52840-sense

# This has to be the absolute path to the RIOT base directory:
RIOTBASE ?= $(CURDIR)/RIOT

# GNRC IPv6 / 6LoWPAN networking
USEMODULE += netdev_default
USEMODULE += auto_init_gnrc_netif
USEMODULE += gnrc_ipv6_default
USEMODULE += gnrc_icmpv6_echo

# Import unicoap
USEMODULE += unicoap

# Import server submodule
USEMODULE += unicoap_server
# Cross-file CoAP resource definitions
USEMODULE += unicoap_server_resource_declarations

# Import client submodule (outgoing requests for later use)
USEMODULE += unicoap_client
# URI support for client requests
USEMODULE += unicoap_client_uri
# CoAP over UDP transport
USEMODULE += unicoap_driver_udp

# The Raspberry Pi border router `riot-raspi-4` runs radvd on lowpan0 with
#   prefix  2001:67c:254:b0b2:affe:4000::/84
#   address 2001:67c:254:b0b2:affe:4000::1
CFLAGS += -DCONFIG_IEEE802154_DEFAULT_CHANNEL=14
CFLAGS += -DCONFIG_IEEE802154_DEFAULT_PANID=0x23
CFLAGS += -DCONFIG_GNRC_IPV6_NIB_SLAAC=1
CFLAGS += -DCONFIG_GNRC_IPV6_NIB_ARSM=1
CFLAGS += -DCONFIG_GNRC_IPV6_NIB_QUEUE_PKT=1
CFLAGS += -DCONFIG_GNRC_IPV6_NIB_NUMOF=16
CFLAGS += -DUNICOAP_STACK_SIZE='(THREAD_STACKSIZE_DEFAULT + 1024)'
CFLAGS += -DCONFIG_UNICOAP_PDU_SIZE_MAX=256

# CoRE Resource Directory endpoint (uses unicoap backend from RIOT fork)
USEMODULE += cord_ep_standalone
CFLAGS += -DCONFIG_CORD_EP_AUTO_DISCOVER=1
CFLAGS += '-DCORD_EP_PREFIX="twomagotchi-"'
CFLAGS += -DCORD_EP_SUFFIX_LEN=8
ifndef CONFIG_CORD_LT
  CFLAGS += -DCONFIG_CORD_LT=60
endif

# Display: ILI9341 over SPI with LVGL on top. disp_dev and auto_init_screen
# initialize the display and LVGL before main() is called.
# The display is only wired on the Feather Sense; set USE_DISPLAY=0 to build
# a CoAP-only image (e.g. for BOARD=native).
USE_DISPLAY ?= $(if $(filter adafruit-feather-nrf52840-sense,$(BOARD)),1,0)

USEMODULE += shell
USEMODULE += shell_cmds_default
USEMODULE += ps
USEMODULE += ztimer
USEMODULE += ztimer_sec

ifeq (1,$(USE_DISPLAY))
  DIRS += display
  USEMODULE += display
  INCLUDES += -I$(CURDIR)/inc
  INCLUDES += -I$(CURDIR)/display/include
  USEMODULE += disp_dev
  USEMODULE += ili9341
  USEPKG += lvgl
  USEMODULE += lvgl_contrib
  USEMODULE += lvgl_widget_label
endif

# Comment this out to disable code in RIOT that does safety checking
# which is not needed in a production environment but helps in the
# development process:
DEVELHELP ?= 1

# Change this to 0 show compiler invocation lines by default:
QUIET ?= 1

include $(RIOTBASE)/Makefile.include
