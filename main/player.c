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
    switch (state)
    {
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
    if (player == NULL)
    {
        return false;
    }

    switch (player->state)
    {
    case PLAYER_STATE_READY:
        if (event == PLAYER_EVENT_PLAY)
        {
            player->state = PLAYER_STATE_PLAYING;
            player->next_frame = 0;
            return true;
        }
        break;

    case PLAYER_STATE_PLAYING:
        if (event == PLAYER_EVENT_PAUSE)
        {
            player->state = PLAYER_STATE_PAUSED;
            return true;
        }
        if (event == PLAYER_EVENT_STOP)
        {
            player->state = PLAYER_STATE_READY;
            player->next_frame = 0;
            return true;
        }
        break;

    case PLAYER_STATE_PAUSED:
        if (event == PLAYER_EVENT_RESUME)
        {
            player->state = PLAYER_STATE_PLAYING;
            return true;
        }
        if (event == PLAYER_EVENT_STOP)
        {
            player->state = PLAYER_STATE_READY;
            player->next_frame = 0;
            return true;
        }
        break;

    default:
        break;
    }
    return false;
}

static void player_play_frame(player_context_t *player)
{
    printf("Playing frame %" PRIu32 "\n", player->next_frame);
    player->next_frame++;
}

void player_task(void *task_arg)
{
    QueueHandle_t event_queue = (QueueHandle_t)task_arg;
    player_context_t player = {
        .state = PLAYER_STATE_READY,
        .next_frame = 0,
    };
    TickType_t frame_interval = pdMS_TO_TICKS(APP_FRAME_INTERVAL_MS);
    if (frame_interval == 0)
    {
        frame_interval = 1;
    }

    TickType_t last_frame_tick = 0;

    for (;;)
    {
        TickType_t wait_ticks = portMAX_DELAY;
        if (player.state == PLAYER_STATE_PLAYING)
        {
            TickType_t elapsed = xTaskGetTickCount() - last_frame_tick;
            wait_ticks = (elapsed >= frame_interval) ? 0 : (frame_interval - elapsed);
        }

        player_event_t event;
        if (xQueueReceive(event_queue, &event, wait_ticks) == pdTRUE)
        {
            player_state_t old_state = player.state;
            if (player_handle_event(&player, event))
            {
                printf("[PLAYER] %s -> %s\n", player_state_name(old_state),
                       player_state_name(player.state));
                if (player.state == PLAYER_STATE_PLAYING)
                {
                    player_play_frame(&player);
                    last_frame_tick = xTaskGetTickCount();
                }
            }
        }
        if (player.state == PLAYER_STATE_PLAYING)
        {
            TickType_t now = xTaskGetTickCount();
            if ((TickType_t)(now - last_frame_tick) >= frame_interval)
            {
                player_play_frame(&player);
                last_frame_tick += frame_interval; /* Keep a steady cadence. */
                if ((TickType_t)(now - last_frame_tick) >= frame_interval)
                {
                    last_frame_tick = now;
                }
            }
        }
    }
}
