#include "../../Config.h"

#ifdef DELUMINATOR_WAND

void setup() {
    Serial.begin(115200);
    Serial.println("[WAND] Deluminator wand booting");
}

void loop() { delay(1); }

#endif  // DELUMINATOR_WAND
