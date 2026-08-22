/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : freertos.c
  * @brief          : FreeRTOS System Monitor
  ******************************************************************************
  */
/* USER CODE END Header */


/* Includes ------------------------------------------------------------------*/

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"

#include "main.h"
#include "cmsis_os.h"

#include "usbd_cdc_if.h"

#include <stdio.h>
#include <string.h>


/* -------------------------------------------------------------------------- */
/* EXTERNAL VARIABLES                                                          */
/* -------------------------------------------------------------------------- */


/*
 * Main counter.
 *
 * Defined in main.c.
 */
extern volatile uint16_t counter;


/*
 * UART statistics.
 */
extern volatile uint32_t uart2_rx_count;
extern volatile uint32_t uart2_error_count;


/*
 * USB statistics.
 */
extern volatile uint32_t usb_tx_count;
extern volatile uint32_t usb_busy_count;


/*
 * LED control.
 */
extern volatile uint8_t led_enabled;


/*
 * Task heartbeat counters.
 */
extern volatile uint32_t led_heartbeat;
extern volatile uint32_t monitor_heartbeat;
extern volatile uint32_t uart_heartbeat;
extern volatile uint32_t command_heartbeat;


/* -------------------------------------------------------------------------- */
/* TASK HANDLES                                                                */
/* -------------------------------------------------------------------------- */

osThreadId_t LEDTaskHandle;

osThreadId_t MonitorTaskHandle;

osThreadId_t UARTTaskHandle;

osThreadId_t CommandTaskHandle;


/* -------------------------------------------------------------------------- */
/* TASK ATTRIBUTES                                                             */
/* -------------------------------------------------------------------------- */

const osThreadAttr_t LEDTask_attributes =
{
    .name = "LEDTask",

    .stack_size = 256 * 4,

    .priority =
        (osPriority_t)osPriorityNormal
};


const osThreadAttr_t MonitorTask_attributes =
{
    .name = "MonitorTask",

    .stack_size = 768 * 4,

    .priority =
        (osPriority_t)osPriorityNormal
};


const osThreadAttr_t UARTTask_attributes =
{
    .name = "UARTTask",

    .stack_size = 384 * 4,

    .priority =
        (osPriority_t)osPriorityAboveNormal
};


const osThreadAttr_t CommandTask_attributes =
{
    .name = "CommandTask",

    .stack_size = 768 * 4,

    .priority =
        (osPriority_t)osPriorityAboveNormal
};


/* -------------------------------------------------------------------------- */
/* QUEUES                                                                      */
/* -------------------------------------------------------------------------- */


/*
 * USART2 receive queue.
 */
QueueHandle_t uart2Queue;


/*
 * USB command queue.
 */
QueueHandle_t commandQueue;


/*
 * Maximum USB command size.
 */
#define COMMAND_MAX_LENGTH 64


/* -------------------------------------------------------------------------- */
/* FUNCTION PROTOTYPES                                                         */
/* -------------------------------------------------------------------------- */

void StartLEDTask(void *argument);

void StartMonitorTask(void *argument);

void StartUARTTask(void *argument);

void StartCommandTask(void *argument);


void MX_FREERTOS_Init(void);


/*
 * UART2 queue function.
 */
void UART2_QueueSendFromISR(
    uint8_t data
);


/*
 * USB command queue function.
 */
void USB_CommandQueueSend(
    uint8_t *data,
    uint32_t length
);


/*
 * Command parser.
 */
static void ProcessCommand(
    char *command
);


/* -------------------------------------------------------------------------- */
/* FREERTOS INITIALIZATION                                                     */
/* -------------------------------------------------------------------------- */

void MX_FREERTOS_Init(void)
{
    /*
     * ------------------------------------------------------
     * Create USART2 receive queue.
     * ------------------------------------------------------
     */
    uart2Queue =
        xQueueCreate(
            256,
            sizeof(uint8_t)
        );


    /*
     * ------------------------------------------------------
     * Create USB command queue.
     * ------------------------------------------------------
     */
    commandQueue =
        xQueueCreate(
            4,
            COMMAND_MAX_LENGTH
        );


    /*
     * ------------------------------------------------------
     * Create LED task.
     * ------------------------------------------------------
     */
    LEDTaskHandle =
        osThreadNew(
            StartLEDTask,
            NULL,
            &LEDTask_attributes
        );


    /*
     * ------------------------------------------------------
     * Create monitor task.
     * ------------------------------------------------------
     */
    MonitorTaskHandle =
        osThreadNew(
            StartMonitorTask,
            NULL,
            &MonitorTask_attributes
        );


    /*
     * ------------------------------------------------------
     * Create UART task.
     * ------------------------------------------------------
     */
    UARTTaskHandle =
        osThreadNew(
            StartUARTTask,
            NULL,
            &UARTTask_attributes
        );


    /*
     * ------------------------------------------------------
     * Create command task.
     * ------------------------------------------------------
     */
    CommandTaskHandle =
        osThreadNew(
            StartCommandTask,
            NULL,
            &CommandTask_attributes
        );


    /*
     * IMPORTANT:
     *
     * Do NOT call:
     *
     * warmup_app_init();
     *
     * here.
     *
     * The scheduler should start immediately.
     */
}


/* -------------------------------------------------------------------------- */
/* UART2 QUEUE FROM ISR                                                        */
/* -------------------------------------------------------------------------- */

void UART2_QueueSendFromISR(
    uint8_t data
)
{
    BaseType_t higherPriorityTaskWoken =
        pdFALSE;


    /*
     * Make sure queue exists.
     */
    if (uart2Queue != NULL)
    {
        /*
         * Send received byte to queue.
         */
        xQueueSendFromISR(
            uart2Queue,
            &data,
            &higherPriorityTaskWoken
        );


        /*
         * Request context switch if necessary.
         */
        portYIELD_FROM_ISR(
            higherPriorityTaskWoken
        );
    }
}


/* -------------------------------------------------------------------------- */
/* USB COMMAND QUEUE                                                           */
/* -------------------------------------------------------------------------- */

void USB_CommandQueueSend(
    uint8_t *data,
    uint32_t length
)
{
    char command[
        COMMAND_MAX_LENGTH
    ];


    /*
     * Limit command length.
     */
    if (length >= COMMAND_MAX_LENGTH)
    {
        length =
            COMMAND_MAX_LENGTH - 1;
    }


    /*
     * Clear command buffer.
     */
    memset(
        command,
        0,
        sizeof(command)
    );


    /*
     * Copy command.
     */
    memcpy(
        command,
        data,
        length
    );


    /*
     * Put command into queue.
     */
    if (commandQueue != NULL)
    {
        xQueueSend(
            commandQueue,
            command,
            0
        );
    }
}


/* -------------------------------------------------------------------------- */
/* LED TASK                                                                    */
/* -------------------------------------------------------------------------- */

void StartLEDTask(
    void *argument
)
{
    (void)argument;


    for (;;)
    {
        /*
         * Update LED heartbeat.
         */
        led_heartbeat++;


        /*
         * LED heartbeat enabled?
         */
        if (led_enabled)
        {
            HAL_GPIO_TogglePin(
                LED_GREEN_GPIO_Port,
                LED_GREEN_Pin
            );
        }
        else
        {
            HAL_GPIO_WritePin(
                LED_GREEN_GPIO_Port,
                LED_GREEN_Pin,
                GPIO_PIN_RESET
            );
        }


        /*
         * 1 second.
         */
        osDelay(1000);
    }
}


/* -------------------------------------------------------------------------- */
/* UART TASK                                                                   */
/* -------------------------------------------------------------------------- */

void StartUARTTask(
    void *argument
)
{
    uint8_t data;

    extern UART_HandleTypeDef huart2;


    (void)argument;


    for (;;)
    {
        /*
         * Wait for UART data.
         */
        if (xQueueReceive(
                uart2Queue,
                &data,
                portMAX_DELAY
            ) == pdTRUE)
        {
            /*
             * Update UART heartbeat.
             */
            uart_heartbeat++;


            /*
             * Echo received data back to USART2.
             */
            HAL_UART_Transmit(
                &huart2,
                &data,
                1,
                100
            );


            /*
             * Forward received UART data
             * to USB CDC.
             */
            if (CDC_Transmit_FS(
                    &data,
                    1
                ) == USBD_OK)
            {
                usb_tx_count++;
            }
            else
            {
                usb_busy_count++;
            }
        }
    }
}


/* -------------------------------------------------------------------------- */
/* MONITOR TASK                                                                */
/* -------------------------------------------------------------------------- */

void StartMonitorTask(
    void *argument
)
{
    char message[1800];


    size_t freeHeap;

    size_t minimumFreeHeap;


    UBaseType_t taskCount;


    UBaseType_t ledStack;

    UBaseType_t monitorStack;

    UBaseType_t uartStack;

    UBaseType_t commandStack;


    uint32_t uptime;

    uint32_t hours;

    uint32_t minutes;

    uint32_t seconds;


    uint32_t heapPercent;


    const char *health;


    (void)argument;


    /*
     * Allow USB CDC to initialize.
     */
    osDelay(4000);


    for (;;)
    {
        /*
         * Update monitor heartbeat.
         */
        monitor_heartbeat++;


        /*
         * --------------------------------------------------
         * Uptime
         * --------------------------------------------------
         */
        uptime =
            HAL_GetTick() / 1000U;


        hours =
            uptime / 3600U;


        minutes =
            (uptime % 3600U) / 60U;


        seconds =
            uptime % 60U;


        /*
         * --------------------------------------------------
         * FreeRTOS heap
         * --------------------------------------------------
         */
        freeHeap =
            xPortGetFreeHeapSize();


        minimumFreeHeap =
            xPortGetMinimumEverFreeHeapSize();


        /*
         * --------------------------------------------------
         * Number of tasks
         * --------------------------------------------------
         */
        taskCount =
            uxTaskGetNumberOfTasks();


        /*
         * --------------------------------------------------
         * Stack monitoring
         * --------------------------------------------------
         */

        ledStack =
            uxTaskGetStackHighWaterMark(
                LEDTaskHandle
            );


        monitorStack =
            uxTaskGetStackHighWaterMark(
                MonitorTaskHandle
            );


        uartStack =
            uxTaskGetStackHighWaterMark(
                UARTTaskHandle
            );


        commandStack =
            uxTaskGetStackHighWaterMark(
                CommandTaskHandle
            );


        /*
         * --------------------------------------------------
         * Heap level
         *
         * 20 KB is used as a simple reference.
         * --------------------------------------------------
         */
        if (freeHeap >= 20480U)
        {
            heapPercent = 100U;
        }
        else
        {
            heapPercent =
                (uint32_t)
                ((freeHeap * 100U) / 20480U);
        }


        if (heapPercent > 100U)
        {
            heapPercent = 100U;
        }


        /*
         * --------------------------------------------------
         * Health calculation
         * --------------------------------------------------
         */
        if ((freeHeap > 4096U) &&
            (ledStack > 20U) &&
            (monitorStack > 20U) &&
            (uartStack > 20U) &&
            (commandStack > 20U))
        {
            health = "HEALTHY";
        }
        else if ((freeHeap > 2048U) &&
                 (ledStack > 10U) &&
                 (monitorStack > 10U))
        {
            health = "WARNING";
        }
        else
        {
            health = "CRITICAL";
        }


        /*
         * --------------------------------------------------
         * Increase main counter.
         * --------------------------------------------------
         */
        counter++;


        /*
         * --------------------------------------------------
         * Build system report.
         * --------------------------------------------------
         */
        snprintf(
            message,
            sizeof(message),

            "\r\n"
            "==================================================\r\n"
            "          STM32F411 FREERTOS MONITOR\r\n"
            "==================================================\r\n"
            "\r\n"

            "[ SYSTEM ]\r\n"
            "Counter           : %u\r\n"
            "Uptime            : %02lu:%02lu:%02lu\r\n"
            "System Clock      : %lu Hz\r\n"
            "HCLK              : %lu Hz\r\n"
            "PCLK1             : %lu Hz\r\n"
            "PCLK2             : %lu Hz\r\n"
            "FreeRTOS Tick     : %lu Hz\r\n"
            "Reset Reason      : %s\r\n"
            "\r\n"

            "[ MEMORY ]\r\n"
            "Free Heap         : %lu bytes\r\n"
            "Minimum Heap      : %lu bytes\r\n"
            "Heap Level        : %lu %%\r\n"
            "\r\n"

            "[ TASKS ]\r\n"
            "Task Count        : %lu\r\n"
            "LED Stack Free    : %lu words\r\n"
            "Monitor Stack     : %lu words\r\n"
            "UART Stack        : %lu words\r\n"
            "Command Stack     : %lu words\r\n"
            "\r\n"

            "[ USART2 ]\r\n"
            "RX Bytes          : %lu\r\n"
            "UART Errors       : %lu\r\n"
            "\r\n"

            "[ USB CDC ]\r\n"
            "TX Count          : %lu\r\n"
            "Busy Count        : %lu\r\n"
            "\r\n"

            "[ HEARTBEAT ]\r\n"
            "LED Heartbeat     : %lu\r\n"
            "Monitor Heartbeat : %lu\r\n"
            "UART Heartbeat    : %lu\r\n"
            "Command Heartbeat : %lu\r\n"
            "\r\n"

            "[ HEALTH ]\r\n"
            "LED Task          : RUNNING\r\n"
            "Monitor Task      : RUNNING\r\n"
            "UART Task         : RUNNING\r\n"
            "Command Task      : RUNNING\r\n"
            "System Health     : %s\r\n"
            "\r\n"

            "==================================================\r\n",

            counter,

            (unsigned long)hours,
            (unsigned long)minutes,
            (unsigned long)seconds,

            (unsigned long)
            HAL_RCC_GetSysClockFreq(),

            (unsigned long)
            HAL_RCC_GetHCLKFreq(),

            (unsigned long)
            HAL_RCC_GetPCLK1Freq(),

            (unsigned long)
            HAL_RCC_GetPCLK2Freq(),

            (unsigned long)
            configTICK_RATE_HZ,

            Get_Reset_Reason(),

            (unsigned long)
            freeHeap,

            (unsigned long)
            minimumFreeHeap,

            (unsigned long)
            heapPercent,

            (unsigned long)
            taskCount,

            (unsigned long)
            ledStack,

            (unsigned long)
            monitorStack,

            (unsigned long)
            uartStack,

            (unsigned long)
            commandStack,

            (unsigned long)
            uart2_rx_count,

            (unsigned long)
            uart2_error_count,

            (unsigned long)
            usb_tx_count,

            (unsigned long)
            usb_busy_count,

            (unsigned long)
            led_heartbeat,

            (unsigned long)
            monitor_heartbeat,

            (unsigned long)
            uart_heartbeat,

            (unsigned long)
            command_heartbeat,

            health
        );


        /*
         * Send monitor report.
         */
        if (CDC_Transmit_FS(
                (uint8_t *)message,
                strlen(message)
            ) == USBD_OK)
        {
            usb_tx_count++;
        }
        else
        {
            usb_busy_count++;
        }


        /*
         * Report every 5 seconds.
         */
        osDelay(5000);
    }
}


/* -------------------------------------------------------------------------- */
/* COMMAND TASK                                                                */
/* -------------------------------------------------------------------------- */

void StartCommandTask(
    void *argument
)
{
    char command[
        COMMAND_MAX_LENGTH
    ];


    (void)argument;


    /*
     * Allow USB to initialize.
     */
    osDelay(3000);


    /*
     * Console startup message.
     */
    USB_SendString(
        "\r\n"
        "========================================\r\n"
        " STM32F411 DIAGNOSTIC CONSOLE\r\n"
        "========================================\r\n"
        "Type 'help' for commands.\r\n"
        "\r\n"
    );


    for (;;)
    {
        /*
         * Wait for USB command.
         */
        if (xQueueReceive(
                commandQueue,
                command,
                portMAX_DELAY
            ) == pdTRUE)
        {
            command_heartbeat++;

            ProcessCommand(command);
        }
    }
}


/* -------------------------------------------------------------------------- */
/* COMMAND PROCESSOR                                                           */
/* -------------------------------------------------------------------------- */

static void ProcessCommand(
    char *command
)
{
    char response[1000];


    /*
     * Remove CR/LF.
     */
    command[
        strcspn(
            command,
            "\r\n"
        )
    ] = '\0';


    /*
     * Convert command to lowercase.
     */
    for (uint32_t i = 0;
         command[i] != '\0';
         i++)
    {
        if ((command[i] >= 'A') &&
            (command[i] <= 'Z'))
        {
            command[i] =
                command[i] +
                ('a' - 'A');
        }
    }


    /* ---------------------------------------------------------------------- */
    /* HELP                                                                   */
    /* ---------------------------------------------------------------------- */

    if (strcmp(command, "help") == 0)
    {
        USB_SendString(
            "\r\n"
            "STM32F411 COMMANDS\r\n"
            "-------------------\r\n"
            "help       - Show commands\r\n"
            "status     - Complete status\r\n"
            "heap       - Memory information\r\n"
            "tasks      - Task/stack information\r\n"
            "uptime     - System uptime\r\n"
            "counter    - Show counter\r\n"
            "health     - System health\r\n"
            "uart       - USART2 statistics\r\n"
            "version    - Firmware information\r\n"
            "led on     - Enable LED heartbeat\r\n"
            "led off    - Disable LED heartbeat\r\n"
            "led toggle - Toggle LED now\r\n"
            "clear      - Clear terminal\r\n"
            "reset      - Restart STM32\r\n"
            "\r\n"
        );

        return;
    }


    /* ---------------------------------------------------------------------- */
    /* UPTIME                                                                  */
    /* ---------------------------------------------------------------------- */

    if (strcmp(command, "uptime") == 0)
    {
        uint32_t total;
        uint32_t h;
        uint32_t m;
        uint32_t s;


        total =
            HAL_GetTick() / 1000U;


        h =
            total / 3600U;


        m =
            (total % 3600U) / 60U;


        s =
            total % 60U;


        snprintf(
            response,
            sizeof(response),

            "\r\n"
            "Uptime: %02lu:%02lu:%02lu\r\n"
            "\r\n",

            (unsigned long)h,
            (unsigned long)m,
            (unsigned long)s
        );


        USB_SendString(response);

        return;
    }


    /* ---------------------------------------------------------------------- */
    /* COUNTER                                                                 */
    /* ---------------------------------------------------------------------- */

    if (strcmp(command, "counter") == 0)
    {
        snprintf(
            response,
            sizeof(response),

            "\r\n"
            "Counter: %u\r\n"
            "\r\n",

            counter
        );


        USB_SendString(response);

        return;
    }


    /* ---------------------------------------------------------------------- */
    /* HEAP                                                                    */
    /* ---------------------------------------------------------------------- */

    if (strcmp(command, "heap") == 0)
    {
        snprintf(
            response,
            sizeof(response),

            "\r\n"
            "Free Heap    : %lu bytes\r\n"
            "Minimum Heap : %lu bytes\r\n"
            "\r\n",

            (unsigned long)
            xPortGetFreeHeapSize(),

            (unsigned long)
            xPortGetMinimumEverFreeHeapSize()
        );


        USB_SendString(response);

        return;
    }


    /* ---------------------------------------------------------------------- */
    /* TASKS                                                                   */
    /* ---------------------------------------------------------------------- */

    if (strcmp(command, "tasks") == 0)
    {
        snprintf(
            response,
            sizeof(response),

            "\r\n"
            "Task Count       : %lu\r\n"
            "LED Stack        : %lu words\r\n"
            "Monitor Stack    : %lu words\r\n"
            "UART Stack       : %lu words\r\n"
            "Command Stack    : %lu words\r\n"
            "\r\n",

            (unsigned long)
            uxTaskGetNumberOfTasks(),

            (unsigned long)
            uxTaskGetStackHighWaterMark(
                LEDTaskHandle
            ),

            (unsigned long)
            uxTaskGetStackHighWaterMark(
                MonitorTaskHandle
            ),

            (unsigned long)
            uxTaskGetStackHighWaterMark(
                UARTTaskHandle
            ),

            (unsigned long)
            uxTaskGetStackHighWaterMark(
                CommandTaskHandle
            )
        );


        USB_SendString(response);

        return;
    }


    /* ---------------------------------------------------------------------- */
    /* UART                                                                    */
    /* ---------------------------------------------------------------------- */

    if (strcmp(command, "uart") == 0)
    {
        snprintf(
            response,
            sizeof(response),

            "\r\n"
            "USART2 RX Bytes : %lu\r\n"
            "UART Errors     : %lu\r\n"
            "\r\n",

            (unsigned long)
            uart2_rx_count,

            (unsigned long)
            uart2_error_count
        );


        USB_SendString(response);

        return;
    }


    /* ---------------------------------------------------------------------- */
    /* HEALTH                                                                  */
    /* ---------------------------------------------------------------------- */

    if (strcmp(command, "health") == 0)
    {
        size_t heap;

        UBaseType_t ledStack;
        UBaseType_t monitorStack;
        UBaseType_t uartStack;
        UBaseType_t commandStack;


        heap =
            xPortGetFreeHeapSize();


        ledStack =
            uxTaskGetStackHighWaterMark(
                LEDTaskHandle
            );


        monitorStack =
            uxTaskGetStackHighWaterMark(
                MonitorTaskHandle
            );


        uartStack =
            uxTaskGetStackHighWaterMark(
                UARTTaskHandle
            );


        commandStack =
            uxTaskGetStackHighWaterMark(
                CommandTaskHandle
            );


        if ((heap > 4096U) &&
            (ledStack > 20U) &&
            (monitorStack > 20U) &&
            (uartStack > 20U) &&
            (commandStack > 20U))
        {
            USB_SendString(
                "\r\n"
                "System Health: HEALTHY\r\n"
                "\r\n"
            );
        }
        else if (heap > 2048U)
        {
            USB_SendString(
                "\r\n"
                "System Health: WARNING\r\n"
                "\r\n"
            );
        }
        else
        {
            USB_SendString(
                "\r\n"
                "System Health: CRITICAL\r\n"
                "\r\n"
            );
        }


        return;
    }


    /* ---------------------------------------------------------------------- */
    /* STATUS                                                                  */
    /* ---------------------------------------------------------------------- */

    if (strcmp(command, "status") == 0)
    {
        snprintf(
            response,
            sizeof(response),

            "\r\n"
            "========================================\r\n"
            "             SYSTEM STATUS\r\n"
            "========================================\r\n"
            "Counter       : %u\r\n"
            "Uptime        : %lu sec\r\n"
            "Free Heap     : %lu bytes\r\n"
            "Minimum Heap  : %lu bytes\r\n"
            "Tasks         : %lu\r\n"
            "USART2 RX     : %lu\r\n"
            "UART Errors   : %lu\r\n"
            "USB TX        : %lu\r\n"
            "USB Busy      : %lu\r\n"
            "LED Heartbeat : %lu\r\n"
            "Monitor HB    : %lu\r\n"
            "UART HB       : %lu\r\n"
            "Command HB    : %lu\r\n"
            "System Health : OK\r\n"
            "========================================\r\n"
            "\r\n",

            counter,

            (unsigned long)
            (HAL_GetTick() / 1000U),

            (unsigned long)
            xPortGetFreeHeapSize(),

            (unsigned long)
            xPortGetMinimumEverFreeHeapSize(),

            (unsigned long)
            uxTaskGetNumberOfTasks(),

            (unsigned long)
            uart2_rx_count,

            (unsigned long)
            uart2_error_count,

            (unsigned long)
            usb_tx_count,

            (unsigned long)
            usb_busy_count,

            (unsigned long)
            led_heartbeat,

            (unsigned long)
            monitor_heartbeat,

            (unsigned long)
            uart_heartbeat,

            (unsigned long)
            command_heartbeat
        );


        USB_SendString(response);

        return;
    }


    /* ---------------------------------------------------------------------- */
    /* VERSION                                                                 */
    /* ---------------------------------------------------------------------- */

    if (strcmp(command, "version") == 0)
    {
        USB_SendString(
            "\r\n"
            "Firmware : STM32F411 FreeRTOS Monitor\r\n"
            "Version  : 1.0.0\r\n"
            "RTOS     : FreeRTOS / CMSIS-RTOS2\r\n"
            "USB      : USB CDC\r\n"
            "UART     : USART2\r\n"
            "CPU      : ARM Cortex-M4\r\n"
            "Clock    : 96 MHz\r\n"
            "\r\n"
        );

        return;
    }


    /* ---------------------------------------------------------------------- */
    /* LED ON                                                                  */
    /* ---------------------------------------------------------------------- */

    if (strcmp(command, "led on") == 0)
    {
        led_enabled = 1;


        USB_SendString(
            "\r\n"
            "LED heartbeat: ON\r\n"
            "\r\n"
        );


        return;
    }


    /* ---------------------------------------------------------------------- */
    /* LED OFF                                                                 */
    /* ---------------------------------------------------------------------- */

    if (strcmp(command, "led off") == 0)
    {
        led_enabled = 0;


        HAL_GPIO_WritePin(
            LED_GREEN_GPIO_Port,
            LED_GREEN_Pin,
            GPIO_PIN_RESET
        );


        USB_SendString(
            "\r\n"
            "LED heartbeat: OFF\r\n"
            "\r\n"
        );


        return;
    }


    /* ---------------------------------------------------------------------- */
    /* LED TOGGLE                                                              */
    /* ---------------------------------------------------------------------- */

    if (strcmp(command, "led toggle") == 0)
    {
        HAL_GPIO_TogglePin(
            LED_GREEN_GPIO_Port,
            LED_GREEN_Pin
        );


        USB_SendString(
            "\r\n"
            "LED toggled\r\n"
            "\r\n"
        );


        return;
    }


    /* ---------------------------------------------------------------------- */
    /* CLEAR                                                                   */
    /* ---------------------------------------------------------------------- */

    if (strcmp(command, "clear") == 0)
    {
        USB_SendString(
            "\033[2J\033[H"
        );


        return;
    }


    /* ---------------------------------------------------------------------- */
    /* RESET                                                                   */
    /* ---------------------------------------------------------------------- */

    if (strcmp(command, "reset") == 0)
    {
        USB_SendString(
            "\r\n"
            "System restarting...\r\n"
        );


        osDelay(100);


        NVIC_SystemReset();


        return;
    }


    /* ---------------------------------------------------------------------- */
    /* UNKNOWN COMMAND                                                         */
    /* ---------------------------------------------------------------------- */

    USB_SendString(
        "\r\n"
        "Unknown command.\r\n"
        "Type 'help' for available commands.\r\n"
        "\r\n"
    );
}


/* -------------------------------------------------------------------------- */
/* END OF FILE                                                                 */
/* -------------------------------------------------------------------------- */
