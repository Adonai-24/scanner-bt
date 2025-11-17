/******************************************************************************
 * @Author                : adolnb<loro.lorenzonunez@gmail.com>               *
 * @CreatedDate           : 2025-10-22 18:44:52                               *
 * @LastEditors           : adolnb<loro.lorenzonunez@gmail.com>               *
 * @LastEditDate          : 2025-11-14 19:21:46                               *
 * @FilePath              : main.c                                            *
 * @CopyRight             : © 2025 Adonai LN - B0MB0                          *
 *****************************************************************************/



#include <stdio.h>
#include <string.h>
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_bt.h"
#include "esp_gap_ble_api.h"
#include "esp_bt_main.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "BLE_SCANNER";

// Estructura para almacenar dispositivos vistos recientemente (evitar duplicados)
#define MAX_DEVICES 20
static char seen_devices[MAX_DEVICES][18]; // Array para direcciones MAC
static int device_count = 0;

// -----------------------------------------------------------------------------
// Función para verificar si un dispositivo ya fue visto
// -----------------------------------------------------------------------------
static bool is_device_seen(const char *bda_str)
{
    for (int i = 0; i < device_count; i++) {
        if (strcmp(seen_devices[i], bda_str) == 0) {
            return true;
        }
    }
    return false;
}

// -----------------------------------------------------------------------------
// Función para agregar dispositivo a la lista de vistos
// -----------------------------------------------------------------------------
static void add_device_seen(const char *bda_str)
{
    if (device_count < MAX_DEVICES) {
        strncpy(seen_devices[device_count], bda_str, sizeof(seen_devices[0]) - 1);
        seen_devices[device_count][sizeof(seen_devices[0]) - 1] = '\0';
        device_count++;
    } else {
        // Si el array está lleno, rotar los elementos
        for (int i = 0; i < MAX_DEVICES - 1; i++) {
            strcpy(seen_devices[i], seen_devices[i + 1]);
        }
        strncpy(seen_devices[MAX_DEVICES - 1], bda_str, sizeof(seen_devices[0]) - 1);
        seen_devices[MAX_DEVICES - 1][sizeof(seen_devices[0]) - 1] = '\0';
    }
}

// -----------------------------------------------------------------------------
// Callback que se ejecuta cuando se detecta un evento BLE (dispositivo nuevo, etc.)
// -----------------------------------------------------------------------------
static void gap_callback(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t *param)
{
    switch (event)
    {
    // Evento: Se recibe información de un dispositivo cercano
    case ESP_GAP_BLE_SCAN_RESULT_EVT:
    {
        esp_ble_gap_cb_param_t *scan_result = param;

        // Si el evento es un resultado de escaneo
        if (scan_result->scan_rst.search_evt == ESP_GAP_SEARCH_INQ_RES_EVT)
        {
            // Dirección MAC del dispositivo detectado
            char bda_str[18];
            snprintf(bda_str, sizeof(bda_str), "%02x:%02x:%02x:%02x:%02x:%02x",
                    scan_result->scan_rst.bda[0],
                    scan_result->scan_rst.bda[1],
                    scan_result->scan_rst.bda[2],
                    scan_result->scan_rst.bda[3],
                    scan_result->scan_rst.bda[4],
                    scan_result->scan_rst.bda[5]);

            int rssi = scan_result->scan_rst.rssi; // Intensidad de señal

            // Verificar si ya hemos visto este dispositivo recientemente
            if (!is_device_seen(bda_str))
            {
                // Agregar a la lista de dispositivos vistos
                add_device_seen(bda_str);

                // Mostrar información básica
                ESP_LOGI(TAG, "════════════════════════════════════════");
                ESP_LOGI(TAG, "Dispositivo encontrado: %s", bda_str);
                ESP_LOGI(TAG, "RSSI: %d dBm", rssi);

                // Intentar obtener el nombre si está en el paquete de advertising
                uint8_t *adv_name = NULL;
                uint8_t adv_name_len = 0;
                adv_name = esp_ble_resolve_adv_data(scan_result->scan_rst.ble_adv,
                                                    ESP_BLE_AD_TYPE_NAME_CMPL,
                                                    &adv_name_len);
                if (adv_name != NULL && adv_name_len > 0)
                {
                    char name[32];
                    snprintf(name, sizeof(name), "%.*s", adv_name_len, (char *)adv_name);
                    ESP_LOGI(TAG, "Nombre: %s", name);
                }
                else
                {
                    ESP_LOGI(TAG, "Nombre: No disponible");
                }
                ESP_LOGI(TAG, "════════════════════════════════════════");

                // DELAY GRANDE: Esperar 3 segundos antes de mostrar el siguiente dispositivo
                ESP_LOGI(TAG, "⏳ Esperando 3 segundos para siguiente dispositivo...");
                vTaskDelay(pdMS_TO_TICKS(3000));
            }
        }
        break;
    }

    // Evento: El escaneo ha comenzado
    case ESP_GAP_BLE_SCAN_START_COMPLETE_EVT:
        if (param->scan_start_cmpl.status == ESP_BT_STATUS_SUCCESS)
            ESP_LOGI(TAG, "✅ Escaneo BLE iniciado correctamente.");
        else
            ESP_LOGE(TAG, "❌ Error al iniciar escaneo BLE.");
        break;

    default:
        break;
    }
}

// -----------------------------------------------------------------------------
// Función principal
// -----------------------------------------------------------------------------
void app_main(void)
{
    ESP_LOGI(TAG, "🚀 Iniciando Escáner BLE...");
    
    // 1️⃣ Inicializar NVS (requerido por la pila BT)
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_LOGI(TAG, "🗑  Limpiando NVS...");
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    ESP_LOGI(TAG, "✅ NVS inicializado correctamente");

    // 2️⃣ Inicializar el controlador BT
    ESP_ERROR_CHECK(esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT)); // Desactivar BT clásico
    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_bt_controller_init(&bt_cfg));
    ESP_ERROR_CHECK(esp_bt_controller_enable(ESP_BT_MODE_BLE));
    ESP_LOGI(TAG, "✅ Controlador BLE inicializado");

    // 3️⃣ Inicializar la pila Bluedroid (el stack BLE)
    ESP_ERROR_CHECK(esp_bluedroid_init());
    ESP_ERROR_CHECK(esp_bluedroid_enable());
    ESP_LOGI(TAG, "✅ Bluedroid inicializado");

    // 4️⃣ Registrar el callback para eventos BLE
    ESP_ERROR_CHECK(esp_ble_gap_register_callback(gap_callback));
    ESP_LOGI(TAG, "✅ Callback registrado");

    // 5️⃣ Configurar los parámetros de escaneo BLE
    esp_ble_scan_params_t ble_scan_params = {
        .scan_type = BLE_SCAN_TYPE_PASSIVE,
        .own_addr_type = BLE_ADDR_TYPE_PUBLIC,
        .scan_filter_policy = BLE_SCAN_FILTER_ALLOW_ALL,
        .scan_interval = 0x50,
        .scan_window = 0x30,
        .scan_duplicate = BLE_SCAN_DUPLICATE_DISABLE
    };

    ESP_ERROR_CHECK(esp_ble_gap_set_scan_params(&ble_scan_params));
    ESP_LOGI(TAG, "✅ Parámetros de escaneo configurados");

    // 6️⃣ Iniciar escaneo por tiempo indefinido
    ESP_ERROR_CHECK(esp_ble_gap_start_scanning(0));
    ESP_LOGI(TAG, "✅ Escaneo iniciado");

    ESP_LOGI(TAG, "========================================");
    ESP_LOGI(TAG, "🔍 ESCANEANDO DISPOSITIVOS BLE...");
    ESP_LOGI(TAG, "📝 Cada dispositivo se mostrará con 3 segundos de separación");
    ESP_LOGI(TAG, "========================================");
    
    // Loop principal vacío - el trabajo lo hace el callback
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000)); // Delay de 1 segundo en el loop principal
    }
}