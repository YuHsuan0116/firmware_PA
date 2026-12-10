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
    /* TODO 1: Implement the state transition table from main.tex.
     *
     * Current state | PLAY    | PAUSE  | RESUME  | STOP
     * READY         | PLAYING | --     | --      | --
     * PLAYING       | --      | PAUSED | --      | READY
     * PAUSED        | --      | --     | PLAYING | READY
     *
     * - PLAY from READY and each valid STOP reset next_frame to 0.
     * - PAUSE and RESUME preserve next_frame.
     * - Invalid state/event combinations change nothing and return false.
     * - Valid transitions return true. Do not print or play a frame here.
     */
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
        else if (event == PLAYER_EVENT_STOP)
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
        else if (event == PLAYER_EVENT_STOP)
        {
            player->state = PLAYER_STATE_READY;
            player->next_frame = 0;
            return true;
        }
    default:
        break;
    }

    return false; /* Placeholder: all events are ignored until implemented. */
}

void player_task(void *task_arg)
{
    QueueHandle_t event_queue = (QueueHandle_t)task_arg;
    player_context_t player = {
        .state = PLAYER_STATE_READY,
        .next_frame = 0,
    };

    /* TODO 2: Implement the event-driven playback loop.
     *
     * - READY/PAUSED: block on xQueueReceive with portMAX_DELAY.
     * - PLAYING: wait for an event only until the next frame is due.
     * - Call player_handle_event for each event; log valid changes as
     *   "[PLAYER] READY -> PLAYING" (using the actual old/new state names).
     * - Entering PLAYING from READY or PAUSED plays one frame immediately.
     * - Print "Playing frame <index>" then increment player.next_frame.
     *   Use PRIu32 from <inttypes.h> to print the uint32_t index.
     * - Subsequent frames use APP_FRAME_INTERVAL_MS via pdMS_TO_TICKS.
     * - Preserve the existing deadline when an event is invalid. Recompute
     *   the remaining wait, not a fresh 500 ms wait on every receive.
     * - Check whether a frame is due even if events keep arriving; an invalid
     *   event flood must not starve playback. Handle tick counter wraparound.
     * - PAUSE/STOP must interrupt the wait, without an extra frame afterward.
     * - Only this task may change player or playback timing. No busy waiting
     *   and no unconditional 500 ms delay that blocks event processing.
     */
    player_event_t event;
    TickType_t interval = pdMS_TO_TICKS(APP_FRAME_INTERVAL_MS);
    TickType_t last_frame_ticks = 0, wait_ticks = portMAX_DELAY;
    while (1)
    {
        if (player.state == PLAYER_STATE_READY || player.state == PLAYER_STATE_PAUSED)
            wait_ticks = portMAX_DELAY;
        else if (player.state == PLAYER_STATE_PLAYING)
        {
            TickType_t tmp = xTaskGetTickCount() - last_frame_ticks;
            if (tmp >= interval)
            {
                wait_ticks = 0;
            }
            else
            {
                wait_ticks = interval - tmp;
            }
        }
        bool play = false;
        if (xQueueReceive(event_queue, &event, wait_ticks))
        {
            player_state_t old_state = player.state;
            if (player_handle_event(&player, event))
            {
                printf("[PLAYER] %s -> %s\n", player_state_name(old_state), player_state_name(player.state));
                if (player.state == PLAYER_STATE_PLAYING)
                {
                    play = true;
                }
            }
        }
        if (player.state == PLAYER_STATE_PLAYING)
        {
            TickType_t tmp = xTaskGetTickCount() - last_frame_ticks;
            if (play || tmp >= interval)
            {
                printf("Playing frame %" PRIu32 "\n", player.next_frame);
                player.next_frame++;
                last_frame_ticks = xTaskGetTickCount();
            }
        }
    }
}
