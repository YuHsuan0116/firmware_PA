#include "app_config.h"
#include "console.h"
#include "player.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

void app_main(void)
{
    QueueHandle_t event_queue = xQueueCreate(APP_EVENT_QUEUE_LENGTH, sizeof(player_event_t));
    if (event_queue == NULL) {
        ESP_LOGE("APP", "Failed to create the player event queue");
        return;
    }

    TaskHandle_t player_task_handle;
    if (xTaskCreate(player_task, "player", APP_PLAYER_STACK_SIZE, event_queue,
                    APP_PLAYER_PRIORITY, &player_task_handle) != pdPASS) {
        vQueueDelete(event_queue);
        ESP_LOGE("APP", "Failed to create the player task.");
        return;
    }

    if (xTaskCreate(console_task, "console", APP_CONSOLE_STACK_SIZE, event_queue,
                    APP_CONSOLE_PRIORITY, NULL) != pdPASS) {
        vTaskDelete(player_task_handle);
        vQueueDelete(event_queue);
        ESP_LOGE("APP", "Failed to create the console task.");
    }
}
