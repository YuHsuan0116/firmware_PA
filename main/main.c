#include "app_config.h"
#include "console.h"
#include "player.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

void app_main(void)
{
    /* TODO 4: Initialize the event queue and create both tasks.
     *
     * - Create ONE queue: APP_EVENT_QUEUE_LENGTH items, sizeof(player_event_t).
     * - Check queue allocation before starting any task.
     * - Create player_task and console_task using the stack sizes/priorities
     *   in app_config.h. Pass the SAME QueueHandle_t as each task's argument
     *   (the handle itself, NOT the address of a local variable).
     * - Check both xTaskCreate results against pdPASS. On failure, delete any
     *   task already created before deleting the queue, and log the failure.
     * - Keep the queue alive after app_main returns. Neither task owns it.
     * - Do not create or modify player state here; player_task owns it.
     */
    QueueHandle_t event_queue = xQueueCreate(APP_EVENT_QUEUE_LENGTH, sizeof(player_event_t));
    if (event_queue == NULL)
    {
        ESP_LOGE("APP", "Failed to create event queue.");
        return;
    }

    TaskHandle_t Player_Task = NULL;
    if (xTaskCreate(player_task, "PLAYER_TASK", APP_PLAYER_STACK_SIZE, (void *)event_queue, APP_PLAYER_PRIORITY, &Player_Task) != pdPASS)
    {
        ESP_LOGE("APP", "ERROR: PLAYER_TASK initialization failed.");
        vQueueDelete(event_queue);
        return;
    }
    TaskHandle_t Console_Task = NULL;
    if (xTaskCreate(console_task, "CONSOLE_TASK", APP_CONSOLE_STACK_SIZE, (void *)event_queue, APP_CONSOLE_PRIORITY, &Console_Task) != pdPASS)
    {
        ESP_LOGE("APP", "ERROR: CONSOLE_TASK initialization failed.");
        vTaskDelete(Player_Task);
        vQueueDelete(event_queue);
        return;
    }
}
