/* SignalRGB.c for SignalRGB Protocol */
#include QMK_KEYBOARD_H

#ifndef RAW_ENABLE
#    error "RAW HID Communication is not enabled" //This should be impossible to run into afaik. Common_features ensures RAWHID is enabled.
#endif

#include "qmk_version.h"
#include "protocol/host.h"
#include "version.h"
#include "quantum.h"
#include "signalrgb.h"
#include "color.h"
#include "raw_hid.h"

#if defined(RGBLIGHT_ENABLE) && defined(RGB_MATRIX_ENABLE)
    #define TOTAL_LEDS (RGBLIGHT_LED_COUNT + RGB_MATRIX_LED_COUNT)
    static const uint8_t RGBMATRIX_END = RGB_MATRIX_LED_COUNT;
#elif defined(RGBLIGHT_ENABLE)
    #define TOTAL_LEDS RGBLIGHT_LED_COUNT
    #define RGBMATRIX_END 0
#elif defined(RGB_MATRIX_ENABLE)
    #define TOTAL_LEDS RGB_MATRIX_LED_COUNT
    #define RGBMATRIX_END RGB_MATRIX_LED_COUNT
#else
    #error "At least one of RGBLIGHT_ENABLE or RGB_MATRIX_ENABLE must be defined!"
#endif

uint8_t packet[32];
#if defined(SIGNALRGB_ATOMIC_FRAME_ENABLE) && defined(SIGNALRGB_SUPPORT_ENABLE)
#if !defined(SIGNALRGB_HARDWARE_OVERRIDE_ENABLE) || !defined(RGB_MATRIX_ENABLE)
#    error "Atomic streaming requires SignalRGB hardware ownership support"
#endif
static uint8_t srgb_next_led;
#endif


#if defined(RGB_MATRIX_ENABLE) && defined(SIGNALRGB_HARDWARE_OVERRIDE_ENABLE)
/* The host may remain connected while the keyboard temporarily owns lighting.
 * Do not persist the streaming mode in EEPROM.
 */
static bool srgb_session;
static bool srgb_hardware_override;
static bool srgb_owned;
static bool srgb_saved_enabled;
static uint8_t srgb_saved_mode;

bool signalrgb_host_active(void) {
    return srgb_owned;
}

static void srgb_take_control(void) {
    if (srgb_owned) return;

    srgb_saved_enabled = rgb_matrix_is_enabled();
    rgb_matrix_enable_noeeprom();
    srgb_saved_mode = rgb_matrix_get_mode();
    /* Guard against a stale streaming mode left by an earlier firmware. */
    if (!srgb_saved_mode || srgb_saved_mode == RGB_MATRIX_SIGNALRGB) {
        srgb_saved_mode = RGB_MATRIX_SOLID_COLOR;
    }
    rgb_matrix_mode_noeeprom(RGB_MATRIX_SIGNALRGB);
    srgb_owned = true;
#if defined(SIGNALRGB_ATOMIC_FRAME_ENABLE) && defined(SIGNALRGB_SUPPORT_ENABLE)
    srgb_next_led = 0;
    signalrgb_driver_frame_mode(true);
#endif
}

static void srgb_restore_hardware(void) {
    if (!srgb_owned) return;
    srgb_owned = false;
#if defined(SIGNALRGB_ATOMIC_FRAME_ENABLE) && defined(SIGNALRGB_SUPPORT_ENABLE)
    srgb_next_led = 0;
    signalrgb_driver_frame_mode(false);
#endif
    rgb_matrix_enable_noeeprom();
    rgb_matrix_mode_noeeprom(srgb_saved_mode);
    if (!srgb_saved_enabled) rgb_matrix_disable_noeeprom();
}

void signalrgb_toggle_hardware_override(void) {
    /* Without a host session, a long press must not enter a blank USB mode. */
    if (!srgb_session) return;
    srgb_hardware_override = !srgb_hardware_override;
    if (srgb_hardware_override) {
        srgb_restore_hardware();
    } else {
        srgb_take_control();
    }
}
#endif /* RGB_MATRIX_ENABLE */


void get_qmk_version(void) //Grab the QMK Version the board's firmware is built off of
{
        packet[0] = GET_QMK_VERSION;
        packet[1] = QMK_VERSION_BYTE_1;
        packet[2] = QMK_VERSION_BYTE_2;
        packet[3] = QMK_VERSION_BYTE_3;

        raw_hid_send(packet, 32);
}

void get_signalrgb_protocol_version(void) 
{
        packet[0] = GET_PROTOCOL_VERSION;
        packet[1] = PROTOCOL_VERSION_BYTE_1;
        packet[2] = PROTOCOL_VERSION_BYTE_2;
        packet[3] = PROTOCOL_VERSION_BYTE_3;

        raw_hid_send(packet, 32);
}

void get_unique_identifier(void) //Grab the unique identifier for each specific model of keyboard.
{
        packet[0] = GET_UNIQUE_IDENTIFIER;
        packet[1] = DEVICE_UNIQUE_IDENTIFIER_BYTE_1;
        packet[2] = DEVICE_UNIQUE_IDENTIFIER_BYTE_2;
        packet[3] = DEVICE_UNIQUE_IDENTIFIER_BYTE_3;

        raw_hid_send(packet, 32);
}

void led_streaming(uint8_t *data) //Stream data from HID Packets to Keyboard.
{
#if defined(RGB_MATRIX_ENABLE) && defined(SIGNALRGB_HARDWARE_OVERRIDE_ENABLE)
    if (!srgb_owned) return;
#endif

    uint8_t index = data[1];
    uint8_t numberofleds = data[2]; 
    #if defined(RGBLIGHT_ENABLE)
        if(index + numberofleds > RGBLIGHT_LED_COUNT) {
    #elif defined(RGB_MATRIX_ENABLE)
        if(index + numberofleds > RGB_MATRIX_LED_COUNT) {
    #endif
        packet[1] = DEVICE_ERROR_LED_BOUNDS;
        raw_hid_send(packet,32);
        return; 
    }

    if(numberofleds >= 10)
    {
        packet[1] = DEVICE_ERROR_LED_COUNT;
        raw_hid_send(packet,32);
        return; 
    } 
    

#if defined(SIGNALRGB_ATOMIC_FRAME_ENABLE) && defined(SIGNALRGB_SUPPORT_ENABLE)
    /* Accept only an ordered, complete frame beginning at LED zero.
     * Ignore later packets if the starting packet was missed or declined.
     */
    if (!numberofleds) {
        srgb_next_led = 0;
        return;
    }
    if (index == 0) {
        srgb_next_led = 0;
        if (!signalrgb_driver_begin_frame()) return;
    } else if (!srgb_next_led || index != srgb_next_led) {
        srgb_next_led = 0;
        return;
    }
#endif

    for (uint8_t i = 0; i < numberofleds; i++)
    {
      uint8_t offset = (i * 3) + 3;
      uint8_t  r = data[offset];
      uint8_t  g = data[offset + 1];
      uint8_t  b = data[offset + 2];

      bool isIndicator = false;

      #if defined(NUM_LOCK_LED_INDEX)
      if ( (index + i) == NUM_LOCK_LED_INDEX && host_keyboard_led_state().num_lock ) isIndicator = true;
      #endif

      #if defined(NUM_LOCK_INDEX)
      if ( (index + i) == NUM_LOCK_INDEX && host_keyboard_led_state().num_lock ) isIndicator = true;
      #endif

      #if defined(CAPS_LOCK_LED_INDEX)
      if ( (index + i) == CAPS_LOCK_LED_INDEX && host_keyboard_led_state().caps_lock ) isIndicator = true;
      #endif

      #if defined(CAPS_MAC_WIN_LED_INDEX)
      if ( (index + i) == CAPS_MAC_WIN_LED_INDEX && host_keyboard_led_state().caps_lock ) isIndicator = true;
      #endif

      #if defined(CAPS_LOCK_INDEX)
      if ( (index + i) == CAPS_LOCK_INDEX && host_keyboard_led_state().caps_lock ) isIndicator = true;
      #endif

      #if defined(SCROLL_LOCK_INDEX)
      if ( (index + i) == SCROLL_LOCK_INDEX && host_keyboard_led_state().scroll_lock ) isIndicator = true;
      #endif

      if (isIndicator) {

      #if defined(RGBLIGHT_ENABLE)
      rgblight_setrgb_at(255, 255, 255, index + i);
      #elif defined(RGB_MATRIX_ENABLE)
      rgb_matrix_set_color(index + i, 255, 255, 255);
      #endif

      } else {

      #if defined(RGBLIGHT_ENABLE)
      rgblight_setrgb_at(r, g, b, index + i);
      #elif defined(RGB_MATRIX_ENABLE)
      rgb_matrix_set_color(index + i, r, g, b);
      #endif
        }
     }

#if defined(SIGNALRGB_ATOMIC_FRAME_ENABLE) && defined(SIGNALRGB_SUPPORT_ENABLE)
    srgb_next_led = index + numberofleds;
    if (srgb_next_led == RGB_MATRIX_LED_COUNT) {
        srgb_next_led = 0;
        signalrgb_driver_end_frame();
    }
#endif
}

void signalrgb_mode_enable(void)
{
#if defined(RGB_MATRIX_ENABLE) && defined(SIGNALRGB_HARDWARE_OVERRIDE_ENABLE)
    srgb_session = true;
    if (!srgb_hardware_override) srgb_take_control();
#elif defined(RGB_MATRIX_ENABLE)
    rgb_matrix_mode_noeeprom(RGB_MATRIX_SIGNALRGB); //Set RGB Matrix to SignalRGB Compatible Mode
#endif
}

void signalrgb_mode_disable(void)
{
#if defined(RGB_MATRIX_ENABLE) && defined(SIGNALRGB_HARDWARE_OVERRIDE_ENABLE)
    srgb_session = false;
    srgb_hardware_override = false;
    srgb_restore_hardware();
#elif defined(RGBLIGHT_ENABLE)
    rgblight_reload_from_eeprom();
#elif defined(RGB_MATRIX_ENABLE)
    rgb_matrix_reload_from_eeprom(); //Reloading last effect from eeprom
#endif
}

void get_total_leds(void)//Grab total number of leds that a board has.
{
    packet[0] = GET_TOTAL_LEDS;
    #if defined(RGBLIGHT_ENABLE)
    packet[1] = RGBLIGHT_LED_COUNT;
    #elif defined(RGB_MATRIX_ENABLE)
    packet[1] = RGB_MATRIX_LED_COUNT;
    #endif

    raw_hid_send(packet, 32);
}

void get_firmware_type(void) //Grab which fork of qmk a board is running.
{
    packet[0] = GET_FIRMWARE_TYPE;
    packet[1] = FIRMWARE_TYPE_BYTE;

    raw_hid_send(packet, 32);
}

bool srgb_raw_hid_rx(uint8_t *data, uint8_t length) {
        switch (data[0]) {
        case GET_QMK_VERSION:
           
        get_qmk_version();

        break;
        case GET_PROTOCOL_VERSION:

        get_signalrgb_protocol_version();

        break;
        case GET_UNIQUE_IDENTIFIER:

        get_unique_identifier();

        break;
        case STREAM_RGB_DATA: 

        led_streaming(data);

        break;

        case SET_SIGNALRGB_MODE_ENABLE: 

        signalrgb_mode_enable();

        break;

        case SET_SIGNALRGB_MODE_DISABLE: 

        signalrgb_mode_disable();

        break;

        case GET_TOTAL_LEDS:

        get_total_leds();

        break;

        case GET_FIRMWARE_TYPE:

        get_firmware_type();

        break;

        default:
        return false;
    }
    return true;
}


// This is always fun as different forks call either raw_hid_receive or via_command_kb 
// So this will probably always need to be massaged to work. When in doubt try raw_hid_receive_kb.

#if defined(VIA_ENABLE)
bool via_command_kb(uint8_t *data, uint8_t length) {
    return srgb_raw_hid_rx(data, length);
//void raw_hid_receive_kb(uint8_t *data, uint8_t length) {
//srgb_raw_hid_rx(data, length);
}
#else
void raw_hid_receive(uint8_t *data, uint8_t length) {
    srgb_raw_hid_rx(data, length);
}
#endif
