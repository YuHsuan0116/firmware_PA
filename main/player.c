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
    switch (event)
    {
    case PLAYER_EVENT_PLAY:
        if (player->state == PLAYER_STATE_READY)
        {
            player->state = PLAYER_STATE_PLAYING;
            player->next_frame = 0;
            return true;
        }
        break;
    case PLAYER_EVENT_RESUME:
        if (player->state == PLAYER_STATE_PAUSED)
        {
            player->state = PLAYER_STATE_PLAYING;
            return true;
        }
        break;
    case PLAYER_EVENT_STOP:
        if (player->state == PLAYER_STATE_PAUSED || player->state == PLAYER_STATE_PLAYING)
        {
            player->state = PLAYER_STATE_READY;
            player->next_frame = 0;
            return true;
        }
        break;
    case PLAYER_EVENT_PAUSE:
        if (player->state == PLAYER_STATE_PLAYING)
        {
            player->state = PLAYER_STATE_PAUSED;
            return true;
        }
        break;
    }
    (void)player;
    (void)event;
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
    player_event_t incoming_event;
    TickType_t next_output_time = 0;
    while (true)
    {
        player_state_t player_origin_state = player.state;

        if (player.state == PLAYER_STATE_PAUSED || player.state == PLAYER_STATE_READY)
        {
            if (xQueueReceive(event_queue, &incoming_event, portMAX_DELAY) && player_handle_event(&player, incoming_event))
            {
                printf("[PLAYER] %s -> %s\n", player_state_name(player_origin_state), player_state_name(player.state));
                if (player.state == PLAYER_STATE_PLAYING)
                {
                    printf("Playing frame %lu\n", player.next_frame++);
                    next_output_time = xTaskGetTickCount() + pdMS_TO_TICKS(APP_FRAME_INTERVAL_MS);
                }
            }
        }
        else if (player.state == PLAYER_STATE_PLAYING)
        {
            TickType_t now = xTaskGetTickCount();
            if (xQueueReceive(event_queue, &incoming_event, (((int32_t)(next_output_time - now) > 0) ? (next_output_time - now) : 0)) == pdTRUE)
            {
                if (player_handle_event(&player, incoming_event))
                {
                    printf("[PLAYER] %s -> %s\n", player_state_name(player_origin_state), player_state_name(player.state));
                    continue;
                }
            }
            now = xTaskGetTickCount();
            if ((int32_t)(now - next_output_time) >= 0)
            {
                printf("Playing frame %lu\n", player.next_frame++);
                next_output_time += pdMS_TO_TICKS(APP_FRAME_INTERVAL_MS);
            }
        }
    }
    (void)event_queue;
    (void)player;
    ESP_LOGW("PLAYER", "TODO 2 is not implemented; deleting placeholder task.");
    vTaskDelete(NULL); /* Replace with the task loop; tasks must not return. */
}
