#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include "config.h"

// ========== НАСТРОЙКИ ПО УМОЛЧАНИЮ ДЛЯ АЛИСЫ (ЕСЛИ НЕ ЗАДАНЫ В CONFIG.H) ==========
#ifndef YANDEX_ALICE_ENABLED
#define YANDEX_ALICE_ENABLED false
#endif

#ifndef YANDEX_ALICE_TOKEN
#define YANDEX_ALICE_TOKEN ""
#endif

#ifndef YANDEX_ALICE_INTERVAL
#define YANDEX_ALICE_INTERVAL 60000UL // 60 секунд между плановыми отправками в Яндекс
#endif

// ========== ВНУТРЕННЕЕ СОСТОЯНИЕ МОДУЛЯ АЛИСЫ ==========
static unsigned long lastAliceUpdate = 0;
static float lastAliceTemp = -999.0f;
static float lastAliceHum = -999.0f;

// ========== ФУНКЦИЯ ОТПРАВКИ ДАННЫХ В ЯНДЕКС АЛИСУ (ЧЕРЕЗ ШЛЮЗ ДОМОВЁНОК КУЗЯ / ALEXSTAR.RU) ==========
inline bool sendAliceData(float temp, float hum) {
    if (isnan(temp) || isnan(hum)) return false;
    if (strlen(YANDEX_ALICE_TOKEN) == 0 || strcmp(YANDEX_ALICE_TOKEN, "YOUR_ALICE_TOKEN") == 0) {
        return false;
    }

    if (WiFi.status() != WL_CONNECTED) return false;

    WiFiClientSecure secureClient;
    secureClient.setInsecure(); // Пропуск валидации цепочки сертификатов для экономии RAM и защиты от истечения CA
    secureClient.setTimeout(3000); // 3 секунды таймаут, чтобы не блокировать цикл loop()

    HTTPClient http;
    http.setReuse(false);
    http.setTimeout(3000);

    // Официальный REST API эндпоинт навыка "Домовёнок Кузя" для Яндекс.Диалогов
    const char* serverUrl = "https://alexstar.ru/api/devices/update";

    if (!http.begin(secureClient, serverUrl)) {
        Serial.println("[Alice] Ошибка инициализации HTTPS соединения!");
        return false;
    }

    http.addHeader("Content-Type", "application/json");

    // Формирование компактного JSON-пакета
    char payload[160];
    snprintf(payload, sizeof(payload),
        "{\"token\":\"%s\",\"temperature\":%.1f,\"humidity\":%.1f}",
        YANDEX_ALICE_TOKEN, temp, hum);

    int httpCode = http.POST((uint8_t*)payload, strlen(payload));
    bool success = false;

    if (httpCode == HTTP_CODE_OK || httpCode == 201 || httpCode == 204) {
        Serial.printf("[Alice] Данные успешно отправлены в Яндекс: %.1f°C, %.1f%%\n", temp, hum);
        lastAliceTemp = temp;
        lastAliceHum = hum;
        success = true;
    } else {
        Serial.printf("[Alice] Ошибка отправки (HTTP %d)\n", httpCode);
    }

    http.end();
    secureClient.stop();
    return success;
}

// ========== ОСНОВНОЙ ЦИКЛ МОДУЛЯ АЛИСЫ (ВЫЗЫВАЕТСЯ В LOOP()) ==========
inline void aliceLoop(float currentTemp, float currentHum) {
#if YANDEX_ALICE_ENABLED
    if (strlen(YANDEX_ALICE_TOKEN) == 0 || strcmp(YANDEX_ALICE_TOKEN, "YOUR_ALICE_TOKEN") == 0) {
        return;
    }

    if (isnan(currentTemp) || isnan(currentHum)) {
        return;
    }

    unsigned long now = millis();

    // Проверяем значительное изменение показаний (дельта >= 0.3°C или >= 2.0% влажности)
    bool significantDelta = (fabs(currentTemp - lastAliceTemp) >= 0.3f) || 
                            (fabs(currentHum - lastAliceHum) >= 2.0f);

    // Отправляем либо по истечении интервала YANDEX_ALICE_INTERVAL, либо сразу при изменении (с троттлингом 20 сек)
    if ((now - lastAliceUpdate >= YANDEX_ALICE_INTERVAL) || 
        (significantDelta && (now - lastAliceUpdate >= 20000UL))) {
        
        lastAliceUpdate = now;
        sendAliceData(currentTemp, currentHum);
    }
#endif
}
