/*
   Copyright 2017 Christian Taedcke <hacking@taedcke.com>

   Licensed under the Apache License, Version 2.0 (the "License");
   you may not use this file except in compliance with the License.
   You may obtain a copy of the License at

       http://www.apache.org/licenses/LICENSE-2.0

   Unless required by applicable law or agreed to in writing, software
   distributed under the License is distributed on an "AS IS" BASIS,
   WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
   See the License for the specific language governing permissions and
   limitations under the License.
 */

#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

#include "esp_wifi.h"
#include "esp_system.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "nvs_flash.h"

#include "sip_client/lwip_udp_client.h"
#include "sip_client/mbedtls_md5.h"
#include "sip_client/sip_client.h"

#include "button_handler.h"

#include <string.h>


static constexpr auto BELL_GPIO_PIN = static_cast<gpio_num_t>(CONFIG_BELL_INPUT_GPIO);
static constexpr auto RING_DURATION_TIMEOUT_MSEC = CONFIG_RING_DURATION;

#if CONFIG_POWER_SAVE_MODEM
#define DEFAULT_PS_MODE WIFI_PS_MODEM
#elif CONFIG_POWER_SAVE_NONE
#define DEFAULT_PS_MODE WIFI_PS_NONE
#else
#define DEFAULT_PS_MODE WIFI_PS_NONE
#endif /*CONFIG_POWER_SAVE_MODEM*/



/* FreeRTOS event group to signal when we are connected properly */
static EventGroupHandle_t wifi_event_group;

/* The event group allows multiple bits for each event, but we only care about one event
 * - are we connected to the AP with an IP? */
const int CONNECTED_BIT = BIT0;

static const char *TAG = "main";

using SipClientT = SipClient<LwipUdpClient, MbedtlsMd5>;

SipClientT client{CONFIG_SIP_USER, CONFIG_SIP_PASSWORD, CONFIG_SIP_SERVER_IP, CONFIG_SIP_SERVER_PORT, CONFIG_LOCAL_IP};

static std::string ip_to_string(const ip4_addr_t *ip)
{
    static constexpr size_t BUFFER_SIZE = 16;
    char buffer[BUFFER_SIZE];
    snprintf(buffer, BUFFER_SIZE, IPSTR, IP2STR(ip));
    return std::string(buffer);
}

// static std::string get_gw_ip_address(const system_event_sta_got_ip_t *got_ip)
// {
//     const ip4_addr_t *gateway = &got_ip->ip_info.gw;
//     return ip_to_string(gateway);
// }

// Get SIP server IP address from configuration
static std::string get_srv_ip_address()
{
    return CONFIG_SIP_SERVER_IP;
}

// Extract local IP address from IP event
static std::string get_local_ip_address(const ip_event_got_ip_t *got_ip)
{
    return ip_to_string(&got_ip->ip_info.ip);
}

// WiFi event handler for station mode
static void wifi_event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    if (event_base == WIFI_EVENT) {
        if (event_id == WIFI_EVENT_STA_START) {
            esp_wifi_connect();
        } else if (event_id == WIFI_EVENT_STA_DISCONNECTED) {
            esp_wifi_connect();
            xEventGroupClearBits(wifi_event_group, CONNECTED_BIT);
            ESP_LOGD(TAG, "WiFi disconnected");
        }
    }
}

// IP event handler for IP assignment
static void ip_event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        client.set_server_ip(get_srv_ip_address());
        client.set_my_ip(get_local_ip_address(event));
        xEventGroupSetBits(wifi_event_group, CONNECTED_BIT);
        ESP_LOGI(TAG, "Got IP address: " IPSTR, IP2STR(&event->ip_info.ip));
    }
}

static void initialize_wifi(void)
{
    // Initialize TCP/IP stack
    ESP_ERROR_CHECK(esp_netif_init());

    // Create event loop
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    
    // Create WiFi station interface
    esp_netif_create_default_wifi_sta();

    // WiFi configuration
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    // Register WiFi event handlers
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, nullptr));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &ip_event_handler, nullptr));

    // Configure WiFi
    wifi_config_t wifi_config = {};
    strncpy((char *)wifi_config.sta.ssid, CONFIG_WIFI_SSID, sizeof(wifi_config.sta.ssid) - 1);
    strncpy((char *)wifi_config.sta.password, CONFIG_WIFI_PASSWORD, sizeof(wifi_config.sta.password) - 1);
    wifi_config.sta.bssid_set = false;

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "WiFi initialization complete with SSID: %s", wifi_config.sta.ssid);
    ESP_LOGI(TAG, "Setting power save mode...");
    esp_wifi_set_ps(DEFAULT_PS_MODE);
}

ButtonInputHandler<SipClientT, BELL_GPIO_PIN, RING_DURATION_TIMEOUT_MSEC> button_input_handler(client);

static void sip_task(void *pvParameters)
{
    for(;;)
    {
        // Wait for WiFi connection
        xEventGroupWaitBits(wifi_event_group, CONNECTED_BIT, false, true, portMAX_DELAY);

        if (!client.is_initialized())
        {
            bool result = client.init();
            ESP_LOGI(TAG, "SIP client initialized %ssuccessfully", result ? "" : "un");
            if (!result)
            {
                ESP_LOGI(TAG, "Waiting to try again...");
                vTaskDelay(pdMS_TO_TICKS(2000));
                continue;
            }

            client.set_event_handler([](const SipClientEvent& event) {
               switch (event.event)
               {
               case SipClientEvent::Event::CALL_START:
                   ESP_LOGI(TAG, "Call start");
                   break;
               case SipClientEvent::Event::CALL_CANCELLED:
                   ESP_LOGI(TAG, "Call cancelled, reason %d", (int) event.cancel_reason);
                   button_input_handler.call_end();
                   break;
               case SipClientEvent::Event::CALL_END:
                   ESP_LOGI(TAG, "Call end");
                   button_input_handler.call_end();
                   vTaskDelay(pdMS_TO_TICKS(500));
                   i2s_pause();
                   break;
               case SipClientEvent::Event::BUTTON_PRESS:
                   ESP_LOGI(TAG, "Got button press: %c for %d milliseconds", event.button_signal, event.button_duration);
                   break;
               }
            });
        }

        client.run();
    }
}

extern "C" void app_main(void)
{
    // Initialize NVS
    ESP_ERROR_CHECK(nvs_flash_init());
    
    // Create WiFi event group
    wifi_event_group = xEventGroupCreate();
    
    // Initialize WiFi
    initialize_wifi();

    // Seed random number generator
    std::srand(esp_random());
    
    // Create SIP client task
    xTaskCreate(&sip_task, "sip_task", 4096, nullptr, 5, nullptr);

    // Run button input handler (blocks forever)
    button_input_handler.run();
}

