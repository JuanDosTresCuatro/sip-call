# Build and Compilation Guide

## Prerequisites

- ESP-IDF 4.4 or later (5.0 recommended)
- ESP32 development board (WEMOS LOLIN32 tested)
- All required hardware components

## Setup Instructions

### 1. Set ESP-IDF Path
```bash
export IDF_PATH=/path/to/esp-idf
export PATH="$IDF_PATH/tools:$PATH"
source $IDF_PATH/export.sh
```

### 2. Configure Project
```bash
cd /path/to/sip-call
idf.py menuconfig
```

**Important Configuration Options:**
- `WiFi Configuration` → Set SSID and password
- `SIP Configuration` → Set server IP, user, password
- `Bell Configuration` → Set input GPIO and call parameters
- `Audio Configuration` (optional) → Enable G.711 codec if needed

### 3. Build Project
```bash
idf.py build
```

### 4. Flash to Device
```bash
idf.py flash
```

### 5. Monitor Output
```bash
idf.py monitor
```

## Build Verification

After building, verify:
1. No compilation errors
2. No deprecated API warnings
3. Binary size is reasonable (~800KB typical)
4. Stack warnings are acceptable

## Common Issues and Solutions

### Issue: "esp_event_loop.h not found"
**Solution:** This header was replaced with `esp_event.h`. Make sure old includes are removed.

**Fix:** Already done in main.cpp

### Issue: "undefined reference to tcpip_adapter_init"
**Solution:** Replace with `esp_netif_init()` + `esp_netif_create_default_wifi_sta()`

**Fix:** Already done in main.cpp

### Issue: "portTICK_RATE_MS is not defined"
**Solution:** Replace with `pdMS_TO_TICKS()` macro for proper tick conversion

**Fix:** Already done in main.cpp and sip_client.h

### Issue: "I2S initialization fails"
**Solution:** Verify I2S pin configuration matches your hardware

**Location:** components/audio_client/include/audio_client/audio_client.h
- MIC pins: GPIO 12 (BCK), 15 (WS), 13 (DATA_IN)
- SPK pins: GPIO 16 (BCK), 14 (WS), 2 (DATA_OUT)

### Issue: "WiFi not connecting"
**Solution:** Check WiFi credentials in menuconfig and DHCP settings

**Debug:** Monitor log should show wifi state transitions

## Performance Tuning

### Stack Sizes
- SIP task: 4096 bytes (current)
- RTP task: 4096 bytes (current)
- Button handler: inline, minimal stack

### Memory Usage
- Expected: ~320 kB of RAM (ESP32 has 512 kB)
- Optimization: Use IRAM for frequently called functions if needed

### Optimization Flags
Edit `main/component.mk` for compile-time optimizations:
```makefile
CXXFLAGS += -std=c++14 -O2  # Add -O2 for optimization
```

## Runtime Verification Checklist

### WiFi Connection
```
[main] Setting WiFi configuration SSID...
[main] WiFi initialization complete with SSID: YOUR_SSID
[main] Got IP address: 192.168.x.x
```

### SIP Registration
```
[sip_client] Starting SIP registration
[sip_client] REGISTER - OK :)
[SipClient] State transition: REGISTER_AUTH → REGISTERED
```

### Button Input
```
[button_handler] GPIO configured for button input
[main] Button press detected
[main] Request to call **611...
```

### Audio I2S
```
[audio_client] I2S initialization successful
[RTPtask] I2S initialized, ready for audio
```

## Testing Scenarios

### Test 1: Startup Sequence
1. Power on device
2. Verify WiFi connects
3. Verify SIP registers
4. Expected: Device ready to receive calls

### Test 2: Call Initiation
1. Press bell button
2. Verify SIP INVITE sent
3. Verify ringing indication
4. Expected: Call established

### Test 3: Audio Flow
1. During active call
2. Verify I2S audio transmission
3. Check RTP statistics
4. Expected: Audio parameters logged

### Test 4: Call Termination
1. Remote side hangs up
2. Verify BYE message received
3. Verify I2S stopped
4. Expected: Return to idle state

## Troubleshooting

### Enable Verbose Logging
Edit main/main.cpp to increase log levels:
```cpp
esp_log_level_set("*", ESP_LOG_VERBOSE);
```

### Memory Leak Detection
Enable heap tracing:
```cpp
heap_trace_init_standalone(trace_record, 100);
heap_trace_start(HEAP_TRACE_LEAKS);
// ... run tests ...
heap_trace_dump(stdout);
```

### Profiling
Monitor is built-in:
```bash
idf.py monitor --print-filter="your_tag"
```

## Build Command Reference

```bash
# Clean build
idf.py clean

# Build with verbose output
idf.py build -v

# Set target chip
idf.py set-target esp32

# Erase flash before flash
idf.py erase-flash

# Full rebuild
idf.py fullclean && idf.py build
```

## Documentation

Refer to MODERNIZATION_CHANGES.md for detailed information about updates made to the codebase.
