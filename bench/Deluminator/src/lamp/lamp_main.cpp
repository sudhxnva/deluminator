#include "../../Config.h"

#ifdef DELUMINATOR_LAMP

void setup() {
    Serial.begin(115200);
    Serial.printf("[LAMP %02d] Deluminator lamp booting\n", DELUMINATOR_LAMP_ID);
}

void loop() { delay(1); }

#endif  // DELUMINATOR_LAMP
