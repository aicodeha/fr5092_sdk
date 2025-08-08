#include "FreeRTOS.h"
#include "task.h"

#include "app_at.h"
#include "app_task.h"
#include "app_bt.h"
#include "app_ble.h"
#include "app_btdm.h"
#include "app_config.h"
#include "app_hid_sdp.h"

static struct co_list event_list;

extern TaskHandle_t app_task_handle;

void hci_controller_read(void);
void hci_host_read(void);

static void app_gpio_wakeup_demo_init(void)
{
    printf("pmu_io0 wakeup init\r\n");  
    
    /*PMU_IO0 Wakeup Init */
    pmu_gpio_int_init(PMU_PIN_0, PMU_GPIO_PULL_UP, 0);
    pmu_enable_isr(PMU_GPIO_PMU_INT_MSK_BIT);   
    
    /* gpio_PD Wakeup Init */ 
    printf("gpio_PD wakeup init\r\n");     
    SYSTEM->PortD_PullSelect = 0x0000ffff;
    SYSTEM->PortD_PullEN = 0x0000ffff;
    SYSTEM->PortD_InputCutoffDisable = 0x0000ffff;
   
    pmu_enable_isr(PMU_GPIO_GROUPH_INT_MSK_BIT | PMU_GPIO_GROUPL_INT_MSK_BIT);
    ool_write(PMU_REG_WKUP_INT_EN,0x03);  
    NVIC_EnableIRQ(PMU_IRQn);   
}
uint8_t sensor_get_motion(int8_t * p_x_delta, int8_t * p_y_delta)
{
	#if 0
	uint8_t data = 0;
    
	sensor_read_reg(MOTION_STATUS_REG, &data);

	if (data & 0x80)
	{
		sensor_read_reg(DELTA_X_REG, &data);
		/* X�᷽��ѡ��΢�� */
		#if 1
		* p_x_delta = (data ^ 0xff) + 1;
		#else
		*p_x_delta = -(data ^ 0xff) + 1;
		#endif

		sensor_read_reg(DELTA_Y_REG, &data);
		/* Y�᷽��ѡ��΢�� */
		#if 0
		* p_y_delta = (data ^ 0xff);
		#else
		*p_y_delta = -(data ^ 0xff) - 1;
		#endif

		return 0;
	}

	return 1;
	#else   // �������
	static uint8_t index;

	index++;
	if (index >= 80)
	{
		index = 0;
	}
	if (index < 20)
	{
		*p_x_delta = 15;
		*p_y_delta = 0;
	}
	else if (index < 40)
	{
		*p_x_delta = 0;
		*p_y_delta = -15;
	}
	else if (index < 60)
	{
		*p_x_delta = -15;
		*p_y_delta = 0;
	}
	else
	{
		*p_x_delta = 0;
		*p_y_delta = 15;
	}

	return 0;
	#endif
}
static void app_task_event_handler(void)
{
    struct app_task_event *event = NULL;

    taskENTER_CRITICAL();
    event = (struct app_task_event *)co_list_pop_front(&event_list);
    taskEXIT_CRITICAL();

    if(event) {
        switch(event->event_type) {
            case APP_TASK_EVENT_AT_CMD:
                app_at_cmd_recv_handler(event->param, event->param_len);
                break;
            case APP_TASK_EVENT_HOST_INITED:
                app_btdm_start();
                break;            
            case APP_TASK_EVENT_PMU_WAKEUP:
                printf("this is pmu_io0 wakeup\r\n");
                break;
             case APP_TASK_EVENT_PORT_WAKEUP:
                printf("this is gpio_PD wakeup\r\n");
                break;           
            case APP_TASK_EVENT_BUTTON:
            {

            } break;
            
            case APP_TASK_EVENT_HID_SEND:
            {
                int8_t x_delta = 0;
                int8_t y_delta = 0;
                uint8_t buff[4] = {0, 10, 10, 0};
                
                sensor_get_motion(&x_delta, &y_delta);
                
                buff[1] = x_delta;
                buff[2] = y_delta;
                bt_hid_send_mouse_data(buff, sizeof(buff));
                
                static uint8_t per_8ms = 0;
                per_8ms++;
                if (per_8ms == 200/8)
                {
                    per_8ms = 0;
//                    printf("btdm_get_mem_usage:%d\r\n", btdm_get_mem_usage(0));
//                    btdm_get_mem_usage(0);
                }
                //printf("APP_TASK_EVENT_HID_SEND\r\n");
            } break;

            default:
                break;
        }

        vPortFree((void *)event);
    }
}

void app_task_event_post(struct app_task_event *event, bool high)
{
    uint32_t old_basepri;
    
    if(xPortIsInsideInterrupt()) {
        BaseType_t pxHigherPriorityTaskWoken = pdFALSE;
        old_basepri = taskENTER_CRITICAL_FROM_ISR();
        if(high) {
            co_list_push_front(&event_list, &event->hdr);
        }
        else {
            co_list_push_back(&event_list, &event->hdr);
        }
        taskEXIT_CRITICAL_FROM_ISR(old_basepri);
        vTaskNotifyGiveFromISR(app_task_handle, &pxHigherPriorityTaskWoken);
        portYIELD_FROM_ISR(pxHigherPriorityTaskWoken);
    }
    else {
        taskENTER_CRITICAL();
        if(high) {
            co_list_push_front(&event_list, &event->hdr);
        }
        else {
            co_list_push_back(&event_list, &event->hdr);
        }
        taskEXIT_CRITICAL();
        xTaskNotifyGive(app_task_handle);
    }
}

struct app_task_event *app_task_event_alloc(uint8_t event_type, uint32_t param_len, bool block)
{
    struct app_task_event *event = NULL;
    
    while(event == NULL) {
        event = pvPortMalloc(sizeof(struct app_task_event) + param_len);
        if (event == NULL) {
            if (block) {
                vTaskDelay(10);
            }
            else {
                return NULL;
            }
        }
    }
    
    event->event_type = event_type;
    event->param_len = param_len;
    
    return event;
}

static void app_task(void *arg)
{
    co_list_init(&event_list);
    
    app_btdm_init();

    /*
     //wake up demo init
     app_gpio_wakeup_demo_init();
    */
    
    while(1) {
        ulTaskNotifyTake(pdFALSE, portMAX_DELAY);
        app_task_event_handler();
    }
}

void app_task_init(void)
{
    xTaskCreate(app_task, "app", APP_TASK_STACK_SIZE, NULL, APP_TASK_PRIORITY, &app_task_handle);
}
