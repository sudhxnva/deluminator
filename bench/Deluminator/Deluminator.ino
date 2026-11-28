// Deluminator interaction firmware: one sketch, role chosen by board.
//
// 1. Select the board: XIAO_ESP32S3 (wand), ESP32C3 Dev Module with USB CDC on
//    boot enabled (Lamps 01-03), or ESP32 Dev Module (Lamp 04).
// 2. For each C3 lamp, set DELUMINATOR_LAMP_ID (1-3) in Config.h before
//    uploading. The classic ESP32 is always ID 4.
// 3. Set ControllerMac in Config.h to the wand's station MAC if the wand
//    board changes.
//
// setup() and loop() live in src/wand/wand_main.cpp or src/lamp/lamp_main.cpp.
