#pragma once

// ---- WiFi credentials ---------------------------------------------------
#define WIFI_SSID      "YOUR_SSID"
#define WIFI_PASSWORD  "YOUR_PASSWORD"

// ---- Station list -------------------------------------------------------
// Add as many as you like. Shoutcast/Icecast MP3 or AAC streams work best.
// The CV input is mapped linearly across this table.
struct Station {
    const char* name;
    const char* host;     // hostname only, no scheme
    const char* path;     // path including leading '/'
    uint16_t    port;     // usually 80
};

static const Station kStations[] = {
    { "SomaFM Groove Salad", "ice2.somafm.com",    "/groovesalad-128-mp3", 80 },
    { "SomaFM Drone Zone",   "ice2.somafm.com",    "/dronezone-128-mp3",   80 },
    { "SomaFM Deep Space",   "ice2.somafm.com",    "/deepspaceone-128-mp3",80 },
    { "SomaFM Mission Ctrl", "ice2.somafm.com",    "/missioncontrol-128-mp3",80 },
    { "BBC Radio 6 Music",   "stream.live.vc.bbcmedia.co.uk", "/bbc_6music", 80 },
    { "FIP",                 "icecast.radiofrance.fr", "/fip-midfi.mp3",   80 },
    { "KEXP 90.3",           "kexp-mp3-128.streamguys1.com", "/kexp128.mp3", 80 },
    { "Radio Paradise Main", "stream.radioparadise.com", "/mp3-128",        80 },
};
static constexpr size_t kNumStations = sizeof(kStations) / sizeof(kStations[0]);
