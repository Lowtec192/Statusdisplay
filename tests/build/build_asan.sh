g++ -std=gnu++17 -Wall -Wno-unused-function -Wno-sign-compare -DESP32 -DARDUINOJSON_ENABLE_ARDUINO_STRING=1 -DARDUINOJSON_ENABLE_ARDUINO_STREAM=0 -DARDUINOJSON_ENABLE_ARDUINO_PRINT=0 -DARDUINOJSON_ENABLE_PROGMEM=0 \
  -I mock -I libs/ArduinoJson/src -I libs/pubsubclient/src -I ../Statusdisplay \
  test.cpp ../Statusdisplay/Display.cpp ../Statusdisplay/Net.cpp ../Statusdisplay/Rss.cpp ../Statusdisplay/OpenSenseMap.cpp ../Statusdisplay/Screens.cpp ../Statusdisplay/Link.cpp ../Statusdisplay/Hardware.cpp ../Statusdisplay/Sensor.cpp ../Statusdisplay/Beeper.cpp ../Statusdisplay/Settings.cpp ../Statusdisplay/Schedule.cpp ../Statusdisplay/Icons.cpp ../Statusdisplay/Web.cpp \
  libs/pubsubclient/src/PubSubClient.cpp mock/mock.cpp -g -fsanitize=address,undefined -o test_asan
