#pragma once

#include <stddef.h>
#include "net/unicoap.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Registration lifetime in seconds (RFC 9176) */
#ifndef CONFIG_CORD_LT
#define CONFIG_CORD_LT                  (60UL)
#endif

/** @brief Registration update interval in seconds (3/4 of lifetime) */
#ifndef CONFIG_CORD_UPDATE_INTERVAL
#define CONFIG_CORD_UPDATE_INTERVAL     ((CONFIG_CORD_LT / 4) * 3)
#endif

/** @brief Prefix used when auto-generating the endpoint name from LUID */
#ifndef CORD_EP_PREFIX
#define CORD_EP_PREFIX                  "twomagotchi-"
#endif

/** @brief Number of hex characters appended to CORD_EP_PREFIX (must be even) */
#ifndef CORD_EP_SUFFIX_LEN
#define CORD_EP_SUFFIX_LEN              (8U)
#endif

/** @brief Return codes mirroring RIOT's cord_ep module */
enum {
    RD_OK       =  0,   /**< Operation succeeded */
    RD_TIMEOUT  = -1,   /**< Request timed out */
    RD_ERR      = -2,   /**< Generic / protocol error */
    RD_NORD     = -3,   /**< No RD discovered or not registered */
    RD_OVERFLOW = -4,   /**< Buffer overflow */
};

/** @brief Lifecycle events emitted by the standalone RD client */
typedef enum {
    RD_EVENT_REGISTERED,    /**< Successfully registered with an RD */
    RD_EVENT_UPDATED,       /**< Registration lifetime refreshed */
    RD_EVENT_DEREGISTERED,  /**< Registration dropped or removed */
} rd_event_t;

/** @brief Callback invoked on RD registration state changes */
typedef void (*rd_event_cb_t)(rd_event_t event);

/**
 * @brief   Initialize the RD client, register the endpoint name, and start the
 *          background discovery / registration refresh thread
 */
void rd_start(void);

/**
 * @brief   Register a callback for RD registration events
 */
void rd_set_event_cb(rd_event_cb_t cb);

/**
 * @brief   Return the configured or LUID-derived endpoint name (`ep`)
 */
const char *rd_get_ep(void);

/**
 * @brief   Discover the RD registration interface path on a known server
 *
 * Sends `GET /.well-known/core?rt=core.rd` to @p remote.
 */
int rd_discover_regif(const unicoap_endpoint_t *remote, char *regif, size_t maxlen);

/**
 * @brief   Automatically discover an RD without a preconfigured IP address
 *
 * Uses RFC 9176 CoAP multicast discovery (`ff02::fd`, then `ff05::fd`), with a
 * fallback probe of default routers learned from IPv6 Router Advertisements.
 *
 * @param[out] remote   Discovered RD unicast endpoint
 * @param[out] regif    Discovered registration interface path (e.g. `/rd`)
 * @param[in]  maxlen   Size of @p regif buffer
 *
 * @return RD_OK on success, negative RD_* code otherwise
 */
int rd_discover(unicoap_endpoint_t *remote, char *regif, size_t maxlen);

/**
 * @brief   Register this node's unicoap resources with the RD at @p remote
 *
 * If @p regif is NULL or empty, discovers the registration interface first.
 */
int rd_register(const unicoap_endpoint_t *remote, const char *regif);

/**
 * @brief   Refresh the active RD registration (POST to Location-Path)
 */
int rd_update(void);

/**
 * @brief   Deregister from the active RD (DELETE to Location-Path)
 */
int rd_remove(void);

/**
 * @brief   Print current RD registration status to stdout
 */
void rd_dump_status(void);

#ifdef __cplusplus
}
#endif
