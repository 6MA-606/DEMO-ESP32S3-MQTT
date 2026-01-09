/*
 * MQTT Helper Example - Clean and Simple Usage
 */

#include <stdio.h>
#include <string.h>
#include "esp_system.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "nvs_flash.h"
#include "esp_event.h"
#include "protocol_examples_common.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mqtt_helper.h"

static const char *TAG = "app_main";
static bool device_power_on = true;

// Process command messages
static void process_command(const char *data, int len)
{
    char cmd[128] = {0};
    if (len >= sizeof(cmd)) len = sizeof(cmd) - 1;
    memcpy(cmd, data, len);
    
    ESP_LOGI(TAG, "Command received: %s", cmd);
    
    if (strstr(cmd, "power_on")) {
        device_power_on = true;
        mqtt_helper_publish(mqtt_helper_get_status_topic(), 
                           "{\"power\":\"on\",\"message\":\"Device powered on\"}", 1, false);
        ESP_LOGI(TAG, "✅ Device powered ON");
        
    } else if (strstr(cmd, "power_off")) {
        device_power_on = false;
        mqtt_helper_publish(mqtt_helper_get_status_topic(), 
                           "{\"power\":\"off\",\"message\":\"Device powered off\"}", 1, false);
        ESP_LOGI(TAG, "⛔ Device powered OFF");
        
    } else if (strstr(cmd, "reboot")) {
        mqtt_helper_publish(mqtt_helper_get_status_topic(), 
                           "{\"message\":\"Rebooting in 3 seconds...\"}", 1, false);
        ESP_LOGI(TAG, "🔄 Rebooting...");
        vTaskDelay(pdMS_TO_TICKS(3000));
        esp_restart();
        
    } else if (strstr(cmd, "status")) {
        char status[256];
        snprintf(status, sizeof(status),
                 "{\"power\":\"%s\",\"uptime\":%lu,\"free_heap\":%lu,\"idf\":\"%s\"}",
                 device_power_on ? "on" : "off",
                 (unsigned long)(esp_timer_get_time() / 1000000),
                 (unsigned long)esp_get_free_heap_size(),
                 esp_get_idf_version());
        mqtt_helper_publish(mqtt_helper_get_status_topic(), status, 1, false);
        ESP_LOGI(TAG, "📊 Status sent");
        
    } else {
        mqtt_helper_publish(mqtt_helper_get_status_topic(), 
                           "{\"error\":\"Unknown command\"}", 1, false);
        ESP_LOGW(TAG, "❌ Unknown command");
    }
}

// Callback when message received
static void on_mqtt_message(const char *topic, const char *data, int data_len)
{
    ESP_LOGI(TAG, "📩 Message on [%s]: %.*s", topic, data_len, data);
    
    // Check if it's a command
    if (strcmp(topic, mqtt_helper_get_command_topic()) == 0) {
        process_command(data, data_len);
    }
}

// Callback when connected
static void on_mqtt_connected(void)
{
    ESP_LOGI(TAG, "🟢 MQTT Connected!");
    
    // Subscribe to command topic
    mqtt_helper_subscribe(mqtt_helper_get_command_topic(), 1);
    
    // You can subscribe to more topics here
    // mqtt_helper_subscribe("/my/custom/topic", 1);
}

// Callback when disconnected
static void on_mqtt_disconnected(void)
{
    ESP_LOGI(TAG, "🔴 MQTT Disconnected!");
}

void app_main(void)
{
    ESP_LOGI(TAG, "🚀 Starting MQTT Helper Example");
    ESP_LOGI(TAG, "📦 Free memory: %lu bytes", esp_get_free_heap_size());
    ESP_LOGI(TAG, "📌 IDF version: %s", esp_get_idf_version());

    // Initialize NVS
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    // Connect to WiFi
    ESP_ERROR_CHECK(example_connect());

    // ========================================
    // Easy MQTT Configuration - Just 3 steps!
    // ========================================
    
    // Step 1: Configure MQTT
    mqtt_helper_config_t mqtt_config = {
        .broker_hostname = CONFIG_BROKER_HOSTNAME,    // From menuconfig
        .broker_port = CONFIG_BROKER_PORT,            // From menuconfig
        .device_id = "esp32s3",                       // Your device ID
        .heartbeat_interval_sec = 30,                 // Send heartbeat every 30 sec
        .enable_lwt = true,                           // Enable Last Will (offline msg)
        .on_message = on_mqtt_message,                // Message callback
        .on_connected = on_mqtt_connected,            // Connected callback
        .on_disconnected = on_mqtt_disconnected,      // Disconnected callback
    };
    
    // Step 2: Initialize MQTT
    ESP_ERROR_CHECK(mqtt_helper_init(&mqtt_config));
    
    // Step 3: That's it! 🎉
    ESP_LOGI(TAG, "✅ MQTT Helper initialized");
    ESP_LOGI(TAG, "📡 Heartbeat: %s", mqtt_helper_get_heartbeat_topic());
    ESP_LOGI(TAG, "🎮 Command:   %s", mqtt_helper_get_command_topic());
    ESP_LOGI(TAG, "📊 Status:    %s", mqtt_helper_get_status_topic());
    
    // Now you can easily publish messages anytime:
    // mqtt_helper_publish("/my/topic", "Hello MQTT!", 1, false);
}
