#include "player.h"

#include <inttypes.h>
#include <stdio.h>

#include "app_config.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

const char *player_state_name(player_state_t state)
{
    switch (state) {
    case PLAYER_STATE_READY:
        return "READY";
    case PLAYER_STATE_PLAYING:
        return "PLAYING";
    case PLAYER_STATE_PAUSED:
        return "PAUSED";
    default:
        return "UNKNOWN";
    }
}

bool player_handle_event(player_context_t *player, player_event_t event)
{
    switch (event) {
    case PLAYER_EVENT_PLAY:
        if (player->state != PLAYER_STATE_READY) {
            return false;
        }
        player->state = PLAYER_STATE_PLAYING;
        player->next_frame = 0;
        return true;
    case PLAYER_EVENT_PAUSE:
        if (player->state != PLAYER_STATE_PLAYING) {
            return false;
        }
        player->state = PLAYER_STATE_PAUSED;
        return true;
    case PLAYER_EVENT_RESUME:
        if (player->state != PLAYER_STATE_PAUSED) {
            return false;
        }
        player->state = PLAYER_STATE_PLAYING;
        return true;
    case PLAYER_EVENT_STOP:
        if (player->state != PLAYER_STATE_PLAYING &&
            player->state != PLAYER_STATE_PAUSED) {
            return false;
        }
        player->state = PLAYER_STATE_READY;
        player->next_frame = 0;
        return true;
    default:
        return false;
    }
}

void player_task(void *task_arg)
{
    QueueHandle_t event_queue = (QueueHandle_t)task_arg;
    player_context_t player = {
        .state = PLAYER_STATE_READY,
        .next_frame = 0,
    };

    TickType_t frame_interval = pdMS_TO_TICKS(APP_FRAME_INTERVAL_MS);
    if (frame_interval == 0) {
        frame_interval = 1;
    }
    TickType_t last_frame_tick = 0;

    for (;;) {
        player_state_t previous_state = player.state;
        TickType_t wait = portMAX_DELAY;
        if (previous_state == PLAYER_STATE_PLAYING) {
            /* Subtract in the tick counter's width so rollover is harmless. */
            TickType_t elapsed = (TickType_t)(xTaskGetTickCount() - last_frame_tick);
            wait = elapsed < frame_interval ? frame_interval - elapsed : 0;
        }

        player_event_t event;
        if (xQueueReceive(event_queue, &event, wait) == pdPASS &&
            player_handle_event(&player, event)) {
            printf("[PLAYER] %s -> %s\n",
                   player_state_name(previous_state), player_state_name(player.state));
        }

        if (player.state == PLAYER_STATE_PLAYING) {
            TickType_t now = xTaskGetTickCount();
            TickType_t elapsed = (TickType_t)(now - last_frame_tick);
            if (previous_state != PLAYER_STATE_PLAYING || elapsed >= frame_interval) {
                last_frame_tick = now;
                printf("Playing frame %" PRIu32 "\n", player.next_frame);
                ++player.next_frame;
            }
        }
    }
}
