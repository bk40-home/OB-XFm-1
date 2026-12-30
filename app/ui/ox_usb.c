/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kris Bishop (bk40-home) */
/* GLOBAL 3's USB: the port is the computer's, or the host of a USB-MIDI controller (fm1.toml usb_host; plat.h plat_usb_host). Never
 * saved: every power-on is the computer's, so an update always gets in. What a controller held when it goes is let go of in app.c's
 * midi_in. The FM-1 gives the port no power: the controller needs a powered hub or adapter. Part of the unity build. Main loop only. */
static uint8_t usb_host;                    /* 1: HOST is chosen */

static void usb_set(int on)
{
    if (on == usb_host) return;
#ifdef __EMSCRIPTEN__                       /* the simulator in the browser: no port, and as a host it would not hear the page */
    app_say("USB HOST: ON THE FM-1 ONLY", 0);
#else
    usb_host = (uint8_t)on;
    plat_usb_host(on);
#endif
}
static int usb_linked(void) { return usb_host && plat_usb_host_state() == USBH_CONNECTED; }
static const char *usb_word(void) { return usb_host ? "HOST" : "COMPUTER"; }
static const char *usb_device(void)         /* the controller's own name, or that there is none */
{
    const char *const n = plat_usb_host_name();
    return !usb_linked() ? "NONE YET" : *n ? n : "CONNECTED";
}
static void usb_service(void)               /* what happened at the port, said once */
{
    switch (plat_usb_host_msg()) {
    case USBH_MSG_ON: app_say("USB HOST: PLUG IT IN", 0); break;
    case USBH_MSG_OFF: app_say("USB: COMPUTER", 0); break;
    case USBH_MSG_MIDI: { const char *const n = plat_usb_host_name(); app_say("USB:", *n ? n : "CONTROLLER CONNECTED"); break; }
    case USBH_MSG_NOMIDI: app_say("USB: NOT A MIDI DEVICE", 0); break;
    case USBH_MSG_LOW: app_say("USB: DEVICE NOT SUPPORTED", 0); break;
    case USBH_MSG_LOST: app_say("USB: UNPLUGGED", 0); break;
    default: break;
    }
}
