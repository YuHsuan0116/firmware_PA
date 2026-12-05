#include "app_config.h"
#include "console.h"
#include "player.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

static const char *s_tag = "APP";

void app_main(void)
{
    QueueHandle_t event_queue = xQueueCreate(APP_EVENT_QUEUE_LENGTH, sizeof(player_event_t));
    if (event_queue == NULL)
    {
        ESP_LOGE(s_tag, "Failed to create event queue");
        return;
    }

    TaskHandle_t player_handle = NULL;
    if (xTaskCreate(player_task, "player", APP_PLAYER_STACK_SIZE, (void *)event_queue,
                    APP_PLAYER_PRIORITY, &player_handle) != pdPASS)
    {
        ESP_LOGE(s_tag, "Failed to create player task");
        vQueueDelete(event_queue);
        return;
    }

    TaskHandle_t console_handle = NULL;
    if (xTaskCreate(console_task, "console", APP_CONSOLE_STACK_SIZE, (void *)event_queue,
                    APP_CONSOLE_PRIORITY, &console_handle) != pdPASS)
    {
        ESP_LOGE(s_tag, "Failed to create console task");
        vTaskDelete(player_handle);
        vQueueDelete(event_queue);
        return;
    }
    ESP_LOGI(s_tag, "Player and console tasks started");
}
