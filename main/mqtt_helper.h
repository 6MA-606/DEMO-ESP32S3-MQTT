/*
 * MQTT Helper Library - Simple and Easy to Use
 * 
 * Features:
 * - Easy MQTT connection setup
 * - Simple publish/subscribe API
 * - Built-in heartbeat with LWT
 * - Command handling support
 */

#ifndef MQTT_HELPER_H
#define MQTT_HELPER_H

#include <stdbool.h>
#include "mqtt_client.h"

#ifdef __cplusplus
extern "C" {
#endif

// Callback types
typedef void (*mqtt_message_callback_t)(const char *topic, const char *data, int data_len);
typedef void (*mqtt_connected_callback_t)(void);
typedef void (*mqtt_disconnected_callback_t)(void);

// Configuration structure
typedef struct {
    const char *broker_hostname;        // MQTT broker address
    int broker_port;                    // MQTT broker port (default: 1883)
    const char *device_id;              // Unique device ID (used in topics)
    int heartbeat_interval_sec;         // Heartbeat interval in seconds (0 = disable)
    bool enable_lwt;                    // Enable Last Will and Testament
    mqtt_message_callback_t on_message; // Callback when message received
    mqtt_connected_callback_t on_connected;     // Callback when connected
    mqtt_disconnected_callback_t on_disconnected; // Callback when disconnected
} mqtt_helper_config_t;

/**
 * @brief Initialize and start MQTT client
 * 
 * @param config Configuration structure
 * @return esp_err_t ESP_OK on success
 */
esp_err_t mqtt_helper_init(const mqtt_helper_config_t *config);

/**
 * @brief Publish a message to a topic
 * 
 * @param topic Topic to publish to
 * @param message Message string
 * @param qos Quality of Service (0, 1, or 2)
 * @param retain Retain flag
 * @return int Message ID, or -1 on error
 */
int mqtt_helper_publish(const char *topic, const char *message, int qos, bool retain);

/**
 * @brief Subscribe to a topic
 * 
 * @param topic Topic to subscribe to
 * @param qos Quality of Service (0, 1, or 2)
 * @return int Message ID, or -1 on error
 */
int mqtt_helper_subscribe(const char *topic, int qos);

/**
 * @brief Unsubscribe from a topic
 * 
 * @param topic Topic to unsubscribe from
 * @return int Message ID, or -1 on error
 */
int mqtt_helper_unsubscribe(const char *topic);

/**
 * @brief Check if MQTT client is connected
 * 
 * @return true if connected, false otherwise
 */
bool mqtt_helper_is_connected(void);

/**
 * @brief Get the device heartbeat topic
 * 
 * @return const char* Heartbeat topic string
 */
const char* mqtt_helper_get_heartbeat_topic(void);

/**
 * @brief Get the device command topic
 * 
 * @return const char* Command topic string
 */
const char* mqtt_helper_get_command_topic(void);

/**
 * @brief Get the device status topic
 * 
 * @return const char* Status topic string
 */
const char* mqtt_helper_get_status_topic(void);

/**
 * @brief Stop MQTT client
 * 
 * @return esp_err_t ESP_OK on success
 */
esp_err_t mqtt_helper_stop(void);

#ifdef __cplusplus
}
#endif

#endif // MQTT_HELPER_H
