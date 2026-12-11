#include "player.h"

#include <inttypes.h>
#include <stdio.h>

#include "app_config.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

const char *player_state_name(player_state_t state) {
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

bool player_handle_event(player_context_t *player, player_event_t event) {
    if (player->state == PLAYER_STATE_READY) {
        if (event == PLAYER_EVENT_PLAY) {
            player->state = PLAYER_STATE_PLAYING;
            player->next_frame = 0;
            return true;
        }
    } else if (player->state == PLAYER_STATE_PLAYING) {
        if (event == PLAYER_EVENT_PAUSE) {
            player->state = PLAYER_STATE_PAUSED;
            return true;
        }
        if (event == PLAYER_EVENT_STOP) {
            player->state = PLAYER_STATE_READY;
            player->next_frame = 0;
            return true;
        }
    } else if (player->state == PLAYER_STATE_PAUSED) {
        if (event == PLAYER_EVENT_RESUME) {
            player->state = PLAYER_STATE_PLAYING;
            return true;
        }
        if (event == PLAYER_EVENT_STOP) {
            player->state = PLAYER_STATE_READY;
            player->next_frame = 0;
            return true;
        }
    };
    return false; /* Placeholder: all events are ignored until implemented. */
}

void player_task(void *task_arg) {
    QueueHandle_t event_queue = (QueueHandle_t)task_arg;
    player_context_t player = {
        .state = PLAYER_STATE_READY,
        .next_frame = 0,
    };

    TickType_t interval = pdMS_TO_TICKS(APP_FRAME_INTERVAL_MS);
    TickType_t wait_ticks = portMAX_DELAY;
    TickType_t last_frame_ticks = 0;

    while (1) {

        player_event_t event;
        player_state_t old_state = player.state;
        BaseType_t received = xQueueReceive(event_queue, &event, wait_ticks);

        if (received == pdTRUE) {
            if (player_handle_event(&player, event)) {
                printf("[PLAYER] %s -> %s\n", player_state_name(old_state),
                       player_state_name(player.state));
            }
        }

        if (player.state == PLAYER_STATE_READY || player.state == PLAYER_STATE_PAUSED) {
            wait_ticks = portMAX_DELAY;
            continue;
        }

        TickType_t current_ticks = xTaskGetTickCount();
        TickType_t passed_ticks = current_ticks - last_frame_ticks;

        if ((old_state != PLAYER_STATE_PLAYING) || passed_ticks >= interval) {
            printf("Playing frame %" PRIu32 "\n", player.next_frame);
            player.next_frame++;
            last_frame_ticks = current_ticks;
            wait_ticks = interval;
        } else {
            wait_ticks = interval - passed_ticks;
        }
    }
}
