#include "console.h"

#include <stdio.h>
#include <string.h>

#include "app_config.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

bool console_parse_command(const char *line, player_event_t *event)
{
    static const struct
    {
        const char *command;
        player_event_t event;
    } commands[] = {
        {"play", PLAYER_EVENT_PLAY},
        {"pause", PLAYER_EVENT_PAUSE},
        {"resume", PLAYER_EVENT_RESUME},
        {"stop", PLAYER_EVENT_STOP},
    };

    for (size_t i = 0; i < sizeof(commands) / sizeof(commands[0]); ++i)
    {
        if (strcmp(line, commands[i].command) == 0)
        {
            *event = commands[i].event;
            return true;
        }
    }
    return false;
}

void console_task(void *task_arg)
{
    QueueHandle_t event_queue = (QueueHandle_t)task_arg;
    char line[APP_CONSOLE_LINE_CAPACITY];
    size_t length = 0;
    bool discard_line = false;
    bool previous_was_cr = false;
    TickType_t idle_delay = pdMS_TO_TICKS(APP_CONSOLE_IDLE_DELAY_MS);
    if (idle_delay == 0)
    {
        idle_delay = 1;
    }

    // (void)event_queue; /* Remove after TODO 3 uses the queue. */
    puts("Commands: play, pause, resume, stop");
    fputs("> ", stdout);
    fflush(stdout);

    for (;;)
    {
        int ch = getchar();
        if (ch == EOF)
        {
            /* Default ESP-IDF serial reads may be nonblocking. Preserve a
             * partial line, clear EOF, and yield before trying again.
             */
            clearerr(stdin);
            vTaskDelay(idle_delay);
            continue;
        }

        if (previous_was_cr && ch == '\n')
        {
            previous_was_cr = false;
            continue;
        }
        previous_was_cr = (ch == '\r');

        if (ch == '\r' || ch == '\n')
        {
            putchar('\n');
            line[length] = '\0';
            if (discard_line)
            {
                puts("[CONSOLE] Input too long or invalid; command discarded.");
            }
            else if (length > 0)
            {
                player_event_t event;
                if (console_parse_command(line, &event))
                {
                    /* TODO 3: Send event by value to event_queue.
                     * - Use xQueueSend and check the result against pdPASS.
                     * - Choose a blocking wait (e.g. portMAX_DELAY), or report
                     *   a full queue if using a finite timeout. Do not spin.
                     * - Do not change player state or frame index here.
                     * - Remove the placeholder message after implementing.
                     */
                    if (xQueueSend(event_queue, &event, pdMS_TO_TICKS(100)) != pdPASS)
                    {
                        printf("Fail to send an event to queue\n");
                    }
                    // (void)event;
                    // puts("[CONSOLE] TODO 3: event has not been queued.");
                }
                else
                {
                    puts("[CONSOLE] Unknown command. Use play, pause, resume, stop.");
                }
            }
            length = 0;
            discard_line = false;
            fputs("> ", stdout);
            fflush(stdout);
            continue;
        }

        /* Discard the entire line on overflow or unexpected control input;
         * never turn a truncated line into a valid command.
         */
        if (discard_line)
        {
            continue;
        }
        if (ch == '\b' || ch == 127)
        {
            if (length > 0)
            {
                --length;
                fputs("\b \b", stdout);
                fflush(stdout);
            }
        }
        else if (ch < 32 || ch > 126 || length >= sizeof(line) - 1)
        {
            discard_line = true;
        }
        else
        {
            line[length++] = (char)ch;
            putchar(ch);
            fflush(stdout);
        }
    }
}
