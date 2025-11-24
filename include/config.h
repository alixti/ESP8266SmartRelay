#ifndef CONFIG_H
#define CONFIG_H


#ifndef WIFI_SSID
#define WIFI_SSID ""
#endif

#ifndef WIFI_PASSWORD
#define WIFI_PASSWORD ""
#endif

#ifndef DEVICE_HOSTNAME
#define DEVICE_HOSTNAME ""
#endif

#ifndef FAUXMO_DEVICE_NAME
#define FAUXMO_DEVICE_NAME ""
#endif

#ifndef OTA_PASSWORD
#define OTA_PASSWORD ""
#endif

#ifndef OTA_UPLOAD_PORT
#define OTA_UPLOAD_PORT ""
#endif

#ifndef OTA_PORT
#define OTA_PORT 8266
#endif

#ifndef RELAY_PIN
#define RELAY_PIN 0
#endif

#ifndef RELAY_INVERTED
#define RELAY_INVERTED 0
#endif

#ifndef WIFI_CHECK_INTERVAL
#define WIFI_CHECK_INTERVAL 30000
#endif

#endif // CONFIG_H
