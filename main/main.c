#include "app_config.h"
#include "console.h"
#include "player.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

void app_main(void) {
    QueueHandle_t event_queue = xQueueCreate(APP_EVENT_QUEUE_LENGTH, sizeof(player_event_t));
    if (event_queue == NULL) {
        ESP_LOGE("APP", "Failed to create event queue");
        return;
    }
    TaskHandle_t player_task_handle = NULL;
    BaseType_t result = xTaskCreate(player_task, "player_task", APP_PLAYER_STACK_SIZE, event_queue,
                                    APP_PLAYER_PRIORITY, &player_task_handle);
    if (result != pdPASS) {
        ESP_LOGE("APP", "Failed to create player task");
        vQueueDelete(event_queue);
        return;
    }
    result = xTaskCreate(console_task, "console_task", APP_CONSOLE_STACK_SIZE, event_queue,
                         APP_CONSOLE_PRIORITY, NULL);
    if (result != pdPASS) {
        ESP_LOGE("APP", "Failed to create console task");
        vTaskDelete(player_task_handle);
        vQueueDelete(event_queue);
        return;
    }
}
