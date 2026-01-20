/*
 * TikiRemote Display Manager Implementation
 * 
 * E-Paper display driver for CrowPanel 5.79" with LVGL 9
 */

#include "display_manager.h"

// Static member initialization
DisplayManager* DisplayManager::_instance = nullptr;
uint8_t DisplayManager::_lv_buffer1[LVGL_BUFFER_SIZE];
uint8_t DisplayManager::_lv_buffer2[LVGL_BUFFER_SIZE];

// ============================================================================
// Constructor / Destructor
// ============================================================================

DisplayManager::DisplayManager() 
    : _display(nullptr)
    , _state(DISPLAY_UNINITIALIZED)
    , _screen_flushed(false)
    , _power_on(false)
    , _lv_display(nullptr)
    , _state_callback(nullptr)
    , _flush_complete_callback(nullptr)
{
    _instance = this;
}

DisplayManager::~DisplayManager() {
    if (_display) {
        delete _display;
        _display = nullptr;
    }
    _instance = nullptr;
}

// ============================================================================
// Initialization
// ============================================================================

bool DisplayManager::begin() {
    Serial.println("[DISPLAY] Initializing display manager...");
    _setState(DISPLAY_INITIALIZING);
    
    // Power on the display
    powerOn();
    delay(100);
    
    // Initialize hardware
    _initHardware();
    
    // Initialize LVGL
    _initLVGL();
    
    // Wait for initial display update
    Serial.println("[DISPLAY] Waiting for initial display flush...");
    unsigned long start_time = millis();
    const unsigned long INIT_TIMEOUT = 10000; // 10 second timeout
    
    while (!_screen_flushed && (millis() - start_time < INIT_TIMEOUT)) {
        lv_timer_handler();
        delay(50);
    }
    
    if (_screen_flushed) {
        Serial.println("[DISPLAY] Initial display flush complete");
        _setState(DISPLAY_READY);
        return true;
    } else {
        Serial.println("[DISPLAY] WARNING: Initial flush timeout");
        _setState(DISPLAY_READY); // Continue anyway
        return true;
    }
}

void DisplayManager::_initHardware() {
    Serial.println("[DISPLAY] Initializing SPI and E-Paper hardware...");
    
    // Initialize SPI bus
    // SPI pins: SCK=12, MISO=-1 (not used), MOSI=11, CS=45
    SPI.begin(12, -1, 11, EPD_CS_PIN);
    
    // Create display instance
    _display = new EPD_Display_t(GxEPD2_579_GDEY0579T93(
        EPD_CS_PIN,   // CS
        EPD_DC_PIN,   // DC
        EPD_RST_PIN,  // RST
        EPD_BUSY_PIN  // BUSY
    ));
    
    // Initialize display
    _display->init(115200, true, 2, false);
    
    // Wait for display to be ready
    if (_display->pages() > 1) {
        delay(100);
    }
    delay(500);
    
    Serial.printf("[DISPLAY] E-Paper initialized: %dx%d pixels\n", 
                  DISPLAY_WIDTH, DISPLAY_HEIGHT);
}

void DisplayManager::_initLVGL() {
    Serial.println("[DISPLAY] Initializing LVGL...");
    
    // Initialize LVGL library
    lv_init();
    
    // Set tick callback
    lv_tick_set_cb(_lvglTickCallback);
    
    // Create display
    _lv_display = lv_display_create(DISPLAY_WIDTH, DISPLAY_HEIGHT);
    
    // Set flush callback
    lv_display_set_flush_cb(_lv_display, _lvglFlushCallback);
    
    // Set display buffers (double buffered for partial updates)
    lv_display_set_buffers(_lv_display, _lv_buffer1, _lv_buffer2, 
                          LVGL_BUFFER_SIZE, LV_DISPLAY_RENDER_MODE_PARTIAL);
    
    Serial.println("[DISPLAY] LVGL initialized with partial rendering");
    
    // Create test screen to verify display is working
    _createTestScreen();
}

void DisplayManager::_createTestScreen() {
    Serial.println("[DISPLAY] Creating test screen...");
    
    // Get the active screen
    lv_obj_t* screen = lv_screen_active();
    
    // Set screen background to white (for E-paper)
    lv_obj_set_style_bg_color(screen, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    
    // Create main title label
    lv_obj_t* title = lv_label_create(screen);
    lv_label_set_text(title, "TikiRemote");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_color(title, lv_color_black(), 0);
    lv_obj_align(title, LV_ALIGN_CENTER, 0, -60);
    
    // Create subtitle
    lv_obj_t* subtitle = lv_label_create(screen);
    lv_label_set_text(subtitle, "Marine Instrument Display");
    lv_obj_set_style_text_font(subtitle, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(subtitle, lv_color_black(), 0);
    lv_obj_align(subtitle, LV_ALIGN_CENTER, 0, 0);
    
    // Create status line
    lv_obj_t* status = lv_label_create(screen);
    lv_label_set_text(status, "Phase 4: Display OK");
    lv_obj_set_style_text_font(status, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(status, lv_color_black(), 0);
    lv_obj_align(status, LV_ALIGN_CENTER, 0, 50);
    
    // Create display info at bottom
    lv_obj_t* info = lv_label_create(screen);
    char info_text[64];
    snprintf(info_text, sizeof(info_text), "%dx%d E-Paper | LVGL 9", DISPLAY_WIDTH, DISPLAY_HEIGHT);
    lv_label_set_text(info, info_text);
    lv_obj_set_style_text_font(info, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(info, lv_color_black(), 0);
    lv_obj_align(info, LV_ALIGN_BOTTOM_MID, 0, -20);
    
    Serial.println("[DISPLAY] Test screen created");
}

// ============================================================================
// Main Loop
// ============================================================================

void DisplayManager::loop() {
    if (_state == DISPLAY_READY || _state == DISPLAY_BUSY) {
        lv_timer_handler();
    }
}

// ============================================================================
// Display Operations
// ============================================================================

void DisplayManager::refresh() {
    if (_state == DISPLAY_READY) {
        Serial.println("[DISPLAY] Triggering display refresh");
        lv_obj_invalidate(lv_screen_active());
    }
}

void DisplayManager::clear() {
    if (_display) {
        Serial.println("[DISPLAY] Clearing display");
        _display->clearScreen();
    }
}

void DisplayManager::powerOn() {
    if (!_power_on) {
        Serial.println("[DISPLAY] Powering on display");
        pinMode(EPD_POWER_PIN, OUTPUT);
        digitalWrite(EPD_POWER_PIN, HIGH);
        _power_on = true;
        delay(100); // Allow power to stabilize
    }
}

void DisplayManager::powerOff() {
    if (_power_on) {
        Serial.println("[DISPLAY] Powering off display");
        digitalWrite(EPD_POWER_PIN, LOW);
        _power_on = false;
    }
}

// ============================================================================
// State Management
// ============================================================================

void DisplayManager::_setState(DisplayState new_state) {
    if (_state != new_state) {
        Serial.printf("[DISPLAY] State: %d -> %d\n", _state, new_state);
        _state = new_state;
        
        if (_state_callback) {
            _state_callback(_state);
        }
    }
}

// ============================================================================
// LVGL Callbacks (Static)
// ============================================================================

void DisplayManager::_lvglFlushCallback(lv_display_t* disp, const lv_area_t* area, unsigned char* data) {
    if (!_instance || !_instance->_display) {
        lv_display_flush_ready(disp);
        return;
    }
    
    int16_t width = area->x2 - area->x1 + 1;
    int16_t height = area->y2 - area->y1 + 1;
    
    // Debug output for display flush
    Serial.printf("[DISPLAY] Flush: x=%d-%d, y=%d-%d, w=%d, h=%d\n",
                  area->x1, area->x2, area->y1, area->y2, width, height);
    
    // Draw image to E-Paper (skip first 8 bytes which is LVGL header)
    _instance->_display->drawImage((uint8_t*)data + 8, area->x1, area->y1, width, height);
    
    // Signal LVGL that flush is complete
    lv_display_flush_ready(disp);
    
    // Check if full screen flush completed (bottom-right corner)
    bool was_flushed = _instance->_screen_flushed;
    _instance->_screen_flushed = (area->x1 + width == DISPLAY_WIDTH) && 
                                  (area->y1 + height == DISPLAY_HEIGHT);
    
    if (_instance->_screen_flushed && !was_flushed) {
        Serial.println("[DISPLAY] ✓ Full screen flush complete");
        
        if (_instance->_flush_complete_callback) {
            _instance->_flush_complete_callback();
        }
    }
}

uint32_t DisplayManager::_lvglTickCallback() {
    return millis();
}
