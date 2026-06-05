/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : freertos.c
  * Description        : Code for freertos applications
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2024 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "queue.h"
#include "iic_hal.h"
#include "ec_bsp_temp_humi_xxx_handler.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define AHT_CLK_ENABLE __HAL_RCC_GPIOB_CLK_ENABLE()
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */
static float g_temperature = 0;

static uint32_t g_dwt_cnt = 1;
static uint32_t g_dwt_test = 0x123;


iic_bus_t  iic_bus_instance = {
    .IIC_SDA_PORT = GPIOB,
    .IIC_SDA_PIN = GPIO_PIN_13,
    .IIC_SCL_PORT = GPIOB,
    .IIC_SCL_PIN = GPIO_PIN_14
  };
    
/* USER CODE END Variables */
/* Definitions for tempHandlerTask */
osThreadId_t tempHandlerTaskHandle;
const osThreadAttr_t tempHandlerTask_attributes = {
  .name = "tempHandlerTask",
  .stack_size = 128 * 6,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for userTask */
osThreadId_t userTaskHandle;
const osThreadAttr_t userTask_attributes = {
  .name = "userTask",
  .stack_size = 128 * 5,
  .priority = (osPriority_t) osPriorityBelowNormal,
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */
aht21_status_t iic_init_myown(void * bus)
{
        AHT_CLK_ENABLE;
        IICInit(&iic_bus_instance);
        //Could check the register of IIC if required
        return AHT21_OK;
}

aht21_status_t iic_start_myown(void * bus)
{
        IICStart(&iic_bus_instance);
        return AHT21_OK;
}

aht21_status_t iic_stop_myown(void * bus)
{
        IICStop(&iic_bus_instance);
        return AHT21_OK;
}

aht21_status_t pfiic_wait_ack_myown(void * bus)
{
        unsigned char ret = SUCCESS; // should be ErrorStatus but IICWaitAck(X)
        ret = IICWaitAck(&iic_bus_instance);
        if(SUCCESS == ret)
        {
            return AHT21_OK;
        } else {
            return AHT21_ERRORTIMEOUT;
        }
}


aht21_status_t iic_send_ack_myown(void * bus)
{
        IICSendAck(&iic_bus_instance);
        return AHT21_OK;
}

aht21_status_t iic_send_no_ack_myown(void * bus)
{
        IICSendNotAck(&iic_bus_instance);
        return AHT21_OK;
}

aht21_status_t iic_send_byte_myown(void * bus, uint8_t data)
{
        IICSendByte(&iic_bus_instance, data);
        return AHT21_OK;
}

aht21_status_t iic_receive_byte_myown(void * bus, uint8_t * const data)
{
        *data = IICReceiveByte(&iic_bus_instance);
    return AHT21_OK;
}
// 创建队列
temp_humi_status_t os_queue_create_myown(uint32_t item_num, uint32_t item_size, void **queue_handle)
{
    *queue_handle = osMessageQueueNew(item_num, item_size, NULL);
    log_d("queue_handle addr=%p", *queue_handle);
    if(NULL == *queue_handle)
    {
        return TEMP_HUMI_ERRORPARAMETER;
    } else {
        return TEMP_HUMI_OK;
    }
}
// 写队列
temp_humi_status_t os_queue_put_myown(void *queue_handle, void *item, uint32_t timeout)
{
    if (osOK == osMessageQueuePut (queue_handle, item, NULL, timeout))
    {
        return TEMP_HUMI_OK;
    }
    else
    {
        return TEMP_HUMI_RESERVED;
    }
}
// 读队列
temp_humi_status_t os_queue_get_myown(void *queue_handle, void *msg, uint32_t timeout)
{
    if (osOK == osMessageQueueGet (queue_handle, msg, NULL, timeout))
    {
        return TEMP_HUMI_OK;
    }
    else
    {
        return TEMP_HUMI_RESERVED;
    }
}

void temp_humi_callback(float *temperature, float *humidity)
{
    log_d("callback:temperature = %f, humidity = %f", *temperature, *humidity);
    
    //Forbiden :#1035-D: single-precision operand 
    //implicitly converted to double-precision so with (float)1.5
    g_temperature = (*temperature)*(float)1.5;
}

/* USER CODE END FunctionPrototypes */

void temp_humi_handler_thread(void *argument);
void userTaskFunction(void *argument);

void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/**
  * @brief  FreeRTOS initialization
  * @param  None
  * @retval None
  */
void MX_FREERTOS_Init(void) {
  /* USER CODE BEGIN Init */
    
// 构造iic总线实例
static iic_driver_interface_t iic_driver_interface = {
    .pf_iic_init         = iic_init_myown,
    .pf_iic_start        = iic_start_myown,
    .pf_iic_stop         = iic_stop_myown,
    .pf_iic_wait_ack     = pfiic_wait_ack_myown,
    .pf_iic_send_no_ack  = iic_send_no_ack_myown,
    .pf_iic_send_byte    = iic_send_byte_myown,
    .pf_iic_receive_byte = iic_receive_byte_myown,
    .pf_iic_send_ack     = iic_send_ack_myown,
    .pf_critical_enter   = (aht21_status_t (*)(void))vPortEnterCritical,
    .pf_critical_exit    = (aht21_status_t (*)(void))vPortExitCritical
};
    
static yield_interface_t yield_interface =
{
    .pf_rtos_yield       = vTaskDelay
};

// 时间基准
static timebase_interface_t timebase_interface =
{
    .pf_get_tick_count   = HAL_GetTick
};
// RTOS提供的接口
static temp_humi_handler_os_interface_t os_interface =  
{
    .os_delay_ms         = vTaskDelay,
    .os_queue_create     = os_queue_create_myown,
    .os_queue_put        = os_queue_put_myown,
    .os_queue_get        = os_queue_get_myown
};
    

static temp_humi_handler_all_input_arg_t input_arg = 
{
    .iic_driver_interface = &iic_driver_interface,
    .timebase_interface   = &timebase_interface,
    .os_interface         = &os_interface,
    .yield_interface      = &yield_interface
};
    


  /* USER CODE END Init */

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of tempHandlerTask */
    tempHandlerTaskHandle = osThreadNew(temp_humi_handler_thread,\
                                              (void *)&input_arg,\
                                      &tempHandlerTask_attributes);

  /* creation of userTask */
    userTaskHandle = osThreadNew(userTaskFunction,\
                                             NULL,\
                              &userTask_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

}

/* USER CODE BEGIN Header_temp_humi_handler_thread */
/**
  * @brief  Function implementing the tempHandlerTask thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_temp_humi_handler_thread */
__weak void temp_humi_handler_thread(void *argument)
{
  /* USER CODE BEGIN temp_humi_handler_thread */
  /* Infinite loop */
  for(;;)
  {
    osDelay(1);
  }
  /* USER CODE END temp_humi_handler_thread */
}

/* USER CODE BEGIN Header_userTaskFunction */
/**
* @brief Function implementing the userTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_userTaskFunction */
void userTaskFunction(void *argument)
{
  /* USER CODE BEGIN userTaskFunction */
    
        // 采集温度事件
    // static float temperature = 0;
    // static float humidity = 0;
    temp_humi_xxx_event_t event = {
        // .temperature = &temperature,
        // .humidity = &humidity,
        .lifetime = 10000,
        // .timestamp = input_arg->timebase_interface->pfget_tick_count,
        .type = TEMP_HUMI_EVENT_BOTH,
        .pfcallback = temp_humi_callback
    };
  /* Infinite loop */
    for(;;)
    {
          log_d("userTaskFunction start");
          osDelay(2000);
          bsp_temp_humi_xxx_read(&event);
          g_dwt_cnt++;
          if(3 == g_dwt_cnt)
          {
              g_dwt_test = 0x234;
          }
    }
    
  /* USER CODE END userTaskFunction */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/* USER CODE END Application */

