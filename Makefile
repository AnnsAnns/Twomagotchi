# name of your application
APPLICATION = twomagotchi

# If no BOARD is found in the environment, use this default:
BOARD ?= adafruit-feather-nrf52840-sense

# This has to be the absolute path to the RIOT base directory:
RIOTBASE ?= $(CURDIR)/RIOT

# Include the board-specific display configuration header
INCLUDES += -I$(CURDIR)/inc

# Include packages that pull up and auto-init the link layer.
# NOTE: 6LoWPAN will be included if IEEE802.15.4 devices are present
USEMODULE += netdev_default

# use GNRC by default
LWIP_IPV4 ?= 0
LWIP_IPV6 ?= 0

ifeq (,$(filter 1, $(LWIP_IPV4) $(LWIP_IPV6)))
  USEMODULE += auto_init_gnrc_netif
  # Specify the mandatory networking modules
  USEMODULE += gnrc_ipv6_default
  # Additional networking modules that can be dropped if not needed
  USEMODULE += gnrc_icmpv6_echo
else
  ifeq (1,$(LWIP_IPV4))
    USEMODULE += ipv4_addr

    USEMODULE += lwip_arp
    USEMODULE += lwip_ipv4
    USEMODULE += lwip_dhcp_auto
    CFLAGS += -DETHARP_SUPPORT_STATIC_ENTRIES=1
  endif

  ifeq (1,$(LWIP_IPV6))
    USEMODULE += ipv6_addr

    USEMODULE += lwip_ipv6
    USEMODULE += lwip_ipv6_autoconfig
  endif
endif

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

# This module is needed for CoAP over UDP
USEMODULE += unicoap_driver_udp

# This module is needed for CoAP over DTLS
USEMODULE += unicoap_driver_dtls

# The Raspberry Pi border router `riot-raspi-4` runs radvd on lowpan0 with
#   prefix  2001:67c:254:b0b2:affe:4000::/84
#   address 2001:67c:254:b0b2:affe:4000::1
CFLAGS += -DCONFIG_IEEE802154_DEFAULT_CHANNEL=14
CFLAGS += -DCONFIG_IEEE802154_DEFAULT_PANID=0x23
CFLAGS += -DCONFIG_GNRC_IPV6_NIB_ARSM=1
CFLAGS += -DCONFIG_GNRC_IPV6_NIB_QUEUE_PKT=1
CFLAGS += -DCONFIG_GNRC_IPV6_NIB_NUMOF=16

# Display: ILI9341 over SPI with LVGL on top. disp_dev and auto_init_screen
# initialize the display and LVGL before main() is called.
# The display is only wired on the Feather Sense; set USE_DISPLAY=0 to build
# a CoAP-only image (e.g. for BOARD=native).
USE_DISPLAY ?= $(if $(filter adafruit-feather-nrf52840-sense,$(BOARD)),1,0)

ifeq (1,$(USE_DISPLAY))
  DIRS += display
  USEMODULE += display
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
