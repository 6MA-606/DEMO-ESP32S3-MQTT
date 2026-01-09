/*
 * MQTT Helper Library Implementation
 */

#include "mqtt_helper.h"
#include <string.h>
#include <stdio.h>
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/timers.h"

static const char *TAG = "mqtt_helper";

// Internal state
static esp_mqtt_client_handle_t mqtt_client = NULL;
static TimerHandle_t heartbeat_timer = NULL;
static mqtt_helper_config_t current_config = {0};
static bool is_connected = false;

// Topic buffers
static char heartbeat_topic[64] = {0};
static char command_topic[64] = {0};
static char status_topic[64] = {0};

// Forward declarations
static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data);
static void heartbeat_timer_callback(TimerHandle_t xTimer);

// Heartbeat timer callback
static void heartbeat_timer_callback(TimerHandle_t xTimer)
{
    if (mqtt_client != NULL && is_connected) {
        char heartbeat_msg[128];  // Reduced buffer size
        snprintf(heartbeat_msg, sizeof(heartbeat_msg), 
                 "{\"status\":\"online\",\"device\":\"%s\",\"uptime\":%lu,\"free_heap\":%lu}",
                 current_config.device_id,
                 (unsigned long)(esp_timer_get_time() / 1000000),
                 (unsigned long)esp_get_free_heap_size());
        
        mqtt_helper_publish(heartbeat_topic, heartbeat_msg, 1, false);
        ESP_LOGI(TAG, "Heartbeat sent");
    }
}

// MQTT event handler
static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data)
{
    esp_mqtt_event_handle_t event = event_data;
    
    switch ((esp_mqtt_event_id_t)event_id) {
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "MQTT Connected");
        is_connected = true;
        
        // Start heartbeat timer if enabled
        if (current_config.heartbeat_interval_sec > 0 && heartbeat_timer != NULL) {
            xTimerStart(heartbeat_timer, 0);
        }
        
        // Send initial online status
        char online_msg[128];
        snprintf(online_msg, sizeof(online_msg), 
                 "{\"status\":\"online\",\"device\":\"%s\"}", 
                 current_config.device_id);
        mqtt_helper_publish(heartbeat_topic, online_msg, 1, true);
        
        // Call user callback
        if (current_config.on_connected) {
            current_config.on_connected();
        }
        break;
        
    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGI(TAG, "MQTT Disconnected");
        is_connected = false;
        
        // Stop heartbeat timer
        if (heartbeat_timer != NULL) {
            xTimerStop(heartbeat_timer, 0);
        }
        
        // Call user callback
        if (current_config.on_disconnected) {
            current_config.on_disconnected();
        }
        break;
        
    case MQTT_EVENT_SUBSCRIBED:
        ESP_LOGI(TAG, "Subscribed, msg_id=%d", event->msg_id);
        break;
        
    case MQTT_EVENT_UNSUBSCRIBED:
        ESP_LOGI(TAG, "Unsubscribed, msg_id=%d", event->msg_id);
        break;
        
    case MQTT_EVENT_PUBLISHED:
        ESP_LOGD(TAG, "Published, msg_id=%d", event->msg_id);
        break;
        
    case MQTT_EVENT_DATA:
        ESP_LOGI(TAG, "Message received on topic: %.*s", event->topic_len, event->topic);
        
        // Call user callback with message
        if (current_config.on_message) {
            current_config.on_message(event->topic, event->data, event->data_len);
        }
        break;
        
    case MQTT_EVENT_ERROR:
        ESP_LOGE(TAG, "MQTT Error occurred");
        if (event->error_handle->error_type == MQTT_ERROR_TYPE_TCP_TRANSPORT) {
            ESP_LOGE(TAG, "Last error code: 0x%x", event->error_handle->esp_transport_sock_errno);
        }
        break;
        
    default:
        ESP_LOGD(TAG, "Other event id: %d", event->event_id);
        break;
    }
}

esp_err_t mqtt_helper_init(const mqtt_helper_config_t *config)
{
    if (config == NULL || config->broker_hostname == NULL || config->device_id == NULL) {
        ESP_LOGE(TAG, "Invalid configuration");
        return ESP_ERR_INVALID_ARG;
    }
    
    // Save configuration
    memcpy(&current_config, config, sizeof(mqtt_helper_config_t));
    
    // Build topic names
    snprintf(heartbeat_topic, sizeof(heartbeat_topic), "/device/%s/heartbeat", config->device_id);
    snprintf(command_topic, sizeof(command_topic), "/device/%s/command", config->device_id);
    snprintf(status_topic, sizeof(status_topic), "/device/%s/status", config->device_id);
    
    ESP_LOGI(TAG, "Heartbeat topic: %s", heartbeat_topic);
    ESP_LOGI(TAG, "Command topic: %s", command_topic);
    ESP_LOGI(TAG, "Status topic: %s", status_topic);
    
    // Configure MQTT client
    esp_mqtt_client_config_t mqtt_cfg = {
        .broker.address.hostname = config->broker_hostname,
        .broker.address.port = config->broker_port > 0 ? config->broker_port : 1883,
        .broker.address.transport = MQTT_TRANSPORT_OVER_TCP,
        .session.protocol_ver = MQTT_PROTOCOL_V_5,
        .network.disable_auto_reconnect = false,
    };
    
    // Configure Last Will and Testament if enabled
    if (config->enable_lwt) {
        mqtt_cfg.session.last_will.topic = heartbeat_topic;
        mqtt_cfg.session.last_will.msg = "{\"status\":\"offline\",\"reason\":\"unexpected_disconnect\"}";
        mqtt_cfg.session.last_will.qos = 1;
        mqtt_cfg.session.last_will.retain = 1;
    }
    
    // Initialize MQTT client
    mqtt_client = esp_mqtt_client_init(&mqtt_cfg);
    if (mqtt_client == NULL) {
        ESP_LOGE(TAG, "Failed to initialize MQTT client");
        return ESP_FAIL;
    }
    
    // Register event handler
    esp_mqtt_client_register_event(mqtt_client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    
    // Create heartbeat timer if enabled
    if (config->heartbeat_interval_sec > 0) {
        heartbeat_timer = xTimerCreate(
            "heartbeat",
            pdMS_TO_TICKS(config->heartbeat_interval_sec * 1000),
            pdTRUE,  // Auto-reload
            NULL,
            heartbeat_timer_callback
        );
        
        if (heartbeat_timer == NULL) {
            ESP_LOGE(TAG, "Failed to create heartbeat timer");
            return ESP_FAIL;
        }
    }
    
    // Start MQTT client
    esp_err_t err = esp_mqtt_client_start(mqtt_client);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start MQTT client");
        return err;
    }
    
    ESP_LOGI(TAG, "MQTT Helper initialized successfully");
    return ESP_OK;
}

int mqtt_helper_publish(const char *topic, const char *message, int qos, bool retain)
{
    if (mqtt_client == NULL || topic == NULL || message == NULL) {
        ESP_LOGE(TAG, "Invalid parameters for publish");
        return -1;
    }
    
    int msg_id = esp_mqtt_client_publish(mqtt_client, topic, message, 0, qos, retain ? 1 : 0);
    if (msg_id == -1) {
        ESP_LOGE(TAG, "Failed to publish message");
    } else {
        ESP_LOGD(TAG, "Published to %s, msg_id=%d", topic, msg_id);
    }
    
    return msg_id;
}

int mqtt_helper_subscribe(const char *topic, int qos)
{
    if (mqtt_client == NULL || topic == NULL) {
        ESP_LOGE(TAG, "Invalid parameters for subscribe");
        return -1;
    }
    
    int msg_id = esp_mqtt_client_subscribe(mqtt_client, topic, qos);
    if (msg_id == -1) {
        ESP_LOGE(TAG, "Failed to subscribe to %s", topic);
    } else {
        ESP_LOGI(TAG, "Subscribed to %s, msg_id=%d", topic, msg_id);
    }
    
    return msg_id;
}

int mqtt_helper_unsubscribe(const char *topic)
{
    if (mqtt_client == NULL || topic == NULL) {
        ESP_LOGE(TAG, "Invalid parameters for unsubscribe");
        return -1;
    }
    
    int msg_id = esp_mqtt_client_unsubscribe(mqtt_client, topic);
    if (msg_id == -1) {
        ESP_LOGE(TAG, "Failed to unsubscribe from %s", topic);
    } else {
        ESP_LOGI(TAG, "Unsubscribed from %s, msg_id=%d", topic, msg_id);
    }
    
    return msg_id;
}

bool mqtt_helper_is_connected(void)
{
    return is_connected;
}

const char* mqtt_helper_get_heartbeat_topic(void)
{
    return heartbeat_topic;
}

const char* mqtt_helper_get_command_topic(void)
{
    return command_topic;
}

const char* mqtt_helper_get_status_topic(void)
{
    return status_topic;
}

esp_err_t mqtt_helper_stop(void)
{
    if (heartbeat_timer != NULL) {
        xTimerStop(heartbeat_timer, 0);
        xTimerDelete(heartbeat_timer, 0);
        heartbeat_timer = NULL;
    }
    
    if (mqtt_client != NULL) {
        esp_mqtt_client_stop(mqtt_client);
        esp_mqtt_client_destroy(mqtt_client);
        mqtt_client = NULL;
    }
    
    is_connected = false;
    ESP_LOGI(TAG, "MQTT Helper stopped");
    return ESP_OK;
}
