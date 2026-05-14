// =========================================================================
// PSRAM check sketch for ESP32 / ESP32-S3
//
// Flash this, open the Serial Monitor at 115200 baud, and read the output.
// If "PSRAM found" is "yes" and the size is non-zero, your board+build are
// good to go. If it says "no" but you know your module has PSRAM, change
// Tools -> PSRAM to "OPI PSRAM" (modern S3 modules) or "QSPI PSRAM" (older
// 2 MB modules) and re-upload.
// =========================================================================

#include <Arduino.h>

void setup() {
    Serial.begin(115200);
    delay(1000);                       // give the USB serial time to enumerate

    Serial.println();
    Serial.println("=== PSRAM check ===");

    Serial.printf("Chip model       : %s rev %d\n",
                  ESP.getChipModel(), ESP.getChipRevision());
    Serial.printf("Cores            : %d\n",  ESP.getChipCores());
    Serial.printf("CPU freq         : %u MHz\n", ESP.getCpuFreqMHz());
    Serial.printf("Flash size       : %u bytes\n", ESP.getFlashChipSize());

    Serial.println();
    if (psramFound()) {
        Serial.println("PSRAM found      : YES");
    } else {
        Serial.println("PSRAM found      : NO");
        Serial.println("  -> Either the module has no PSRAM, or PSRAM is");
        Serial.println("     not enabled in Tools -> PSRAM. Try OPI PSRAM");
        Serial.println("     first, then QSPI PSRAM if that fails.");
    }
    Serial.printf("PSRAM size       : %u bytes\n", ESP.getPsramSize());
    Serial.printf("PSRAM free       : %u bytes\n", ESP.getFreePsram());
    Serial.printf("PSRAM min free   : %u bytes\n", ESP.getMinFreePsram());
    Serial.printf("PSRAM largest blk: %u bytes\n", ESP.getMaxAllocPsram());

    Serial.println();
    Serial.printf("Heap size        : %u bytes\n", ESP.getHeapSize());
    Serial.printf("Heap free        : %u bytes\n", ESP.getFreeHeap());

    // Try an actual PSRAM allocation as a sanity check.
    Serial.println();
    Serial.println("Trying ps_malloc(1 MB)...");
    void* p = ps_malloc(1024UL * 1024UL);
    if (p) {
        Serial.println("  OK - PSRAM allocation succeeded.");
        free(p);
    } else {
        Serial.println("  FAILED - no usable PSRAM.");
    }

    Serial.println();
    Serial.println("Done. (Sketch will idle.)");
}

void loop() {
    delay(1000);
}
