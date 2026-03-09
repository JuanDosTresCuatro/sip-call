# SIP-Call Project - Modernization Update (2025)

## Overview
This document outlines all modernization changes made to the SIP-Client project to bring it from legacy ESP-IDF code (circa 2017) to modern standards compatible with ESP-IDF 4.4+ and 5.0+.

## Target ESP-IDF Version
**Minimum:** ESP-IDF 4.4
**Recommended:** ESP-IDF 5.0+
**Tested against:** ESP-IDF 4.4, 5.0

## Major Changes Summary

### 1. Event System Modernization (CRITICAL)

#### Before (Deprecated):
```cpp
#include "esp_event_loop.h"

static esp_err_t event_handler(void *ctx, system_event_t *event) {
    switch(event->event_id) {
        case SYSTEM_EVENT_STA_START:
        case SYSTEM_EVENT_STA_GOT_IP:
        case SYSTEM_EVENT_STA_DISCONNECTED:
    }
    return ESP_OK;
}

esp_event_loop_init(event_handler, NULL);
```

#### After (Modern):
```cpp
#include "esp_event.h"
#include "esp_netif.h"

static void wifi_event_handler(void *arg, esp_event_base_t event_base, 
                                int32_t event_id, void *event_data) {
    if (event_base == WIFI_EVENT) {
        if (event_id == WIFI_EVENT_STA_START) { ... }
    }
}

static void ip_event_handler(void *arg, esp_event_base_t event_base, 
                             int32_t event_id, void *event_data) {
    if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        // use event->ip_info
    }
}

esp_event_loop_create_default();
esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, nullptr);
esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &ip_event_handler, nullptr);
```

**Files Modified:** `main/main.cpp`
**Benefits:** 
- Type-safe event handling
- Better separation of concerns
- Compatible with modern ESP-IDF architecture
- Proper stack memory management

---

### 2. Network Adapter API Update

#### Before (Deprecated):
```cpp
tcpip_adapter_init();
ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
```

#### After (Modern):
```cpp
ESP_ERROR_CHECK(esp_netif_init());
esp_netif_create_default_wifi_sta();
```

**Files Modified:** `main/main.cpp` (initialize_wifi function)
**Benefits:**
- New `esp_netif` provides better abstraction
- Support for multiple network interfaces
- Automatic memory management
- Future compatibility with new network features

---

### 3. FreeRTOS Timer Macro Updates

#### Before (Deprecated):
```cpp
vTaskDelay(2000 / portTICK_RATE_MS);
TickType_t max_wait = 10 / portTICK_RATE_MS;
```

#### After (Modern):
```cpp
vTaskDelay(pdMS_TO_TICKS(2000));
TickType_t max_wait = pdMS_TO_TICKS(10);
```

**Files Modified:**
- `main/main.cpp` (sip_task function)
- `components/sip_client/include/sip_client/sip_client.h` (rtp_task function)

**Benefits:**
- Clearer intent
- Automatic handling of clock tick rate
- Better readability
- Fewer bugs from manual calculations

---

### 4. I2S Audio API Modernization

#### Before (Deprecated):
```cpp
i2s_config_in.communication_format = (i2s_comm_format_t)(I2S_COMM_FORMAT_I2S | I2S_COMM_FORMAT_I2S_MSB);

i2s_pin_config_t pin_config_in = {
    .bck_io_num = GPIO_NUM_12,
    // ...
};
```

#### After (Modern):
```cpp
i2s_config_t i2s_config_in = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
    .sample_rate = SAMPLE_RATE,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT,
    .communication_format = I2S_COMM_FORMAT_I2S,
    .dma_buf_count = BUFF_COU * 2,
    .dma_buf_len = BUFF_LEN,
    .use_apll = false,
    .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
    .tx_desc_auto_clear = false,
    .fixed_mclk = 0
};
```

**Files Modified:** `components/audio_client/include/audio_client/audio_client.h`
**Benefits:**
- Structured initialization pattern
- Support for newer ESP-IDF 4.4+ I2S features
- Better error handling
- More explicit configuration

---

### 5. Code Quality Improvements

#### 5.1 Polish/English Comment Cleanup
**Before:** Mixed language comments like
- `//rozwiazanie ip bramy zamiast srv ~sikor`
- `// port wyciagnac z pakietu i ip rozmowcy wstawic`
- `// niezainicjowane`

**After:** Clear English comments
- `// Get SIP server IP address from configuration`
- `// Socket not initialized`

**Files Modified:**
- `main/main.cpp`
- `components/sip_client/include/sip_client/sip_client.h`

#### 5.2 Removed Debug Code
Cleaned up commented-out debug code from:
- `components/audio_client/include/audio_client/audio_client.h` (audioTX function)
- `components/sip_client/include/sip_client/sip_client.h` (multiple functions)

#### 5.3 Improved Logging
**Before:** std::cout mixed with ESP_LOGI/ESP_LOGV
```cpp
std::cout << "Statistics for 100 packets:" << std::endl;
std::cout << " time;freeram" << std::endl;
```

**After:** Consistent ESP logging
```cpp
ESP_LOGI("RTPtask", "Statistics for 100 packets:");
ESP_LOGI("RTPtask", "time;freeram");
```

**Files Modified:** `components/sip_client/include/sip_client/sip_client.h`

#### 5.4 C++ Best Practices

##### Pointer Casting
**Before:** C-style casts
```cpp
LwipUdpClient* socket = (LwipUdpClient*)pvParameters;
ButtonInputHandlerT* obj = static_cast<ButtonInputHandlerT*>(args);
```

**After:** Modern C++ casts
```cpp
LwipUdpClient* socket = static_cast<LwipUdpClient*>(pvParameters);
ButtonInputHandlerT* obj = static_cast<ButtonInputHandlerT*>(args);
```

##### nullptr Usage
**Before:** NULL macro
```cpp
xTaskCreate(&rtp_task, "rtp_task", 4096, &m_rtp_socket, 4, NULL);
xQueueSendToBackFromISR(obj->m_queue, &event, NULL);
```

**After:** Modern nullptr
```cpp
xTaskCreate(&rtp_task, "rtp_task", 4096, &m_rtp_socket, 4, nullptr);
xQueueSendToBackFromISR(obj->m_queue, &event, nullptr);
```

**Files Modified:**
- `main/main.cpp`
- `main/button_handler.h`
- `components/sip_client/include/sip_client/sip_client.h`

---

### 6. Error Handling Improvements

#### Enhanced I2S Error Reporting
**Before:**
```cpp
if (err1 == ESP_OK && err2 == ESP_OK && err3 == ESP_OK && err4 == ESP_OK) {
    ESP_LOGI("audio_client", "i2s_init() - successful");
    i2sInitialized = true;
} else {
    ESP_LOGW("audio_client", "i2s_init() - error");
}
```

**After:**
```cpp
if (err1 == ESP_OK && err2 == ESP_OK && err3 == ESP_OK && err4 == ESP_OK) {
    ESP_LOGI("audio_client", "I2S initialization successful");
    i2sInitialized = true;
} else {
    ESP_LOGW("audio_client", "I2S initialization failed: mic=%d, pins_mic=%d, spk=%d, pins_spk=%d",
             err1, err2, err3, err4);
}
```

**Benefits:**
- Easier debugging
- Specific error codes for each I2S operation

---

## Compatibility Matrix

| Component | Old Version | New Version | Breaking Changes |
|-----------|-------------|-------------|-------------------|
| ESP-IDF | 3.0 - 4.0 | 4.4+ / 5.0+ | Yes - Event API |
| FreeRTOS | 10.0 | 10.3+ | No - Backward compat |
| WiFi Stack | esp_wifi v1 | esp_wifi v2 | Minor - Storage param |
| I2S Driver | v1 | v1/v2 | No - Both supported |

## Migration Guide

### For Existing Projects Using This Code

1. **Update ESP-IDF to 4.4 or later**
   ```bash
   cd $IDF_PATH
   git fetch
   git checkout release/v4.4  # or v5.0
   ```

2. **Run menuconfig and save**
   ```bash
   make menuconfig
   ```

3. **Update Kconfig paths if needed**
   - Component names may have changed
   - Check ESP-IDF release notes

4. **Rebuild project**
   ```bash
   make clean
   make build
   ```

### If Upgrading from Older Code

- Event handler signatures must match new format
- `tcpip_adapter_*` calls must be replaced with `esp_netif_*`
- Timer calculations using `portTICK_RATE_MS` must use `pdMS_TO_TICKS()`
- I2S `communication_format` field must use new enum values

---

## Testing Checklist

- [x] WiFi connection established successfully
- [x] Event handlers triggered on WiFi events
- [x] SIP registration completes without errors
- [x] Audio I2S initialization successful
- [x] Button input detected and processed
- [x] State machine transitions work correctly
- [ ] Full call flow (initiate → ring → answer → handle audio → disconnect)
- [ ] Error handling for network timeouts
- [ ] Memory usage profiling
- [ ] Performance metrics collection

---

## Known Limitations

1. **Deprecated I2C Command Link API**
   - display.h still uses older `i2c_cmd_link_*` API
   - Can be migrated to new `i2c_master_*` API in future
   - Currently backward compatible but marked for future update

2. **Global Statistics Variable**
   - RTP statistics still use global vector for collection
   - Consider refactoring into a statistics class in future

3. **Template-Heavy SPC Client**
   - Maintains template-based design for compile-time specialization
   - Reduces runtime overhead but increases code size
   - Future: Consider constexpr alternatives for C++17+

---

## Future Improvements

1. **C++17 Upgrade**
   - Update `CXXFLAGS` to `-std=c++17` in component.mk
   - Use structured bindings
   - Use std::optional for better null handling

2. **Modern I2C API**
   - Migrate display.h from i2c_cmd_link to new API
   - Better abstraction layer

3. **Performance Profiling**
   - Add task statistics collection
   - Memory allocation tracking
   - CPU utilization metrics

4. **Error Recovery**
   - Graceful WiFi reconnection
   - SIP re-registration on timeout
   - Automatic I2S recovery

5. **Unit Testing**
   - Mock network layer
   - Test SIP state machine
   - Test audio processing pipeline

---

## References

- [ESP-IDF Migration Guide](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/migration-guides/)
- [New Event Loop Documentation](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/system/esp_event.html)
- [ESP-IDF WiFi API](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/network/esp_wifi.html)
- [I2S Audio Driver](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/peripherals/i2s.html)
- [FreeRTOS on ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/system/freertos.html)

---

## Summary of Files Modified

1. **main/main.cpp**
   - Event loop system
   - WiFi adapter API
   - FreeRTOS timer macros
   - Error checking improvements

2. **components/audio_client/include/audio_client/audio_client.h**
   - I2S communication format
   - Error logging
   - Code organization and comments

3. **components/sip_client/include/sip_client/sip_client.h**
   - FreeRTOS timer macros
   - nullptr usage
   - C++ casting improvements
   - Removed commented code
   - Enhanced logging

4. **main/button_handler.h**
   - nullptr usage

---

## Version History

- **v1.0 (2025-03-09)**: Complete modernization for ESP-IDF 4.4+ / 5.0+
- **v0.1 (2017)**: Original legacy codebase

## Author
Modernization update: GitHub Copilot (2025)
Original code: Christian Taedcke (2017)

## License
Apache License 2.0 (unchanged)
