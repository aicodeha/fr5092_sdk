#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "fr30xx.h"

#include "co_util.h"

#include "bt_types.h"
#include "me_api.h"
#include "hid_api.h"
#include "gatt_api.h"
#include "btdm_mem.h"

#include "app_at.h"
#include "app_task.h"
#include "app_ble.h"
#include "app_bt.h"

#define AT_RECV_MAX_LEN             32

static uint8_t app_at_recv_char;
static uint8_t at_recv_buffer[AT_RECV_MAX_LEN];
static uint8_t at_recv_index = 0;
static uint8_t at_recv_state = 0;
extern BtRemoteDevice *last_rem_dev;
extern BtHandler globalHandler;
extern HidChannel HID_Channel;

void btdm_host_send_vendor_cmd(uint8_t type, uint8_t length, void *data);

void btdm_host_vendor_cmd_cmp_evt(uint8_t status, uint8_t len, uint8_t const *param)
{
    printf("status: 0x%02x.\r\n", status);
    for (uint32_t i=0; i<len; i++) {
        printf("%02x ", param[i]);
    }
    printf("\r\n");
}

static void app_at_recv_cmd_A(uint8_t sub_cmd, uint8_t *data)
{
    switch(sub_cmd)
    {
//        case 'A':
//            {
//                mac_addr_t addr;
//                addr.addr[5] = ascii_strn2val((const char *)&data[0], 16, 2);
//                addr.addr[4] = ascii_strn2val((const char *)&data[2], 16, 2);
//                addr.addr[3] = ascii_strn2val((const char *)&data[4], 16, 2);
//                addr.addr[2] = ascii_strn2val((const char *)&data[6], 16, 2);
//                addr.addr[1] = ascii_strn2val((const char *)&data[8], 16, 2);
//                addr.addr[0] = ascii_strn2val((const char *)&data[10], 16, 2);
//                gap_start_conn(&addr, ascii_strn2val((const char *)&data[12], 16, 2), 64, 64, 0, 500);
//            }
//            break;
//        case 'B':
//            {
//                gap_stop_conn();
//            }
//            break;
        case 'A':
            {
                uint8_t addr = ascii_strn2val((const char *)&data[0], 16, 2);
                btdm_host_send_vendor_cmd(0x00, 1, &addr);
            }
            printf("OK\r\n");
            break;
        case 'B':
            {
                uint8_t buffer[2];
                buffer[0] = ascii_strn2val((const char *)&data[0], 16, 2);
                buffer[1] = ascii_strn2val((const char *)&data[3], 16, 2);
                btdm_host_send_vendor_cmd(0x01, 2, (void *)&buffer[0]);
            }
            printf("OK\r\n");
            break;
        case 'C':
            {
                uint32_t addr = ascii_strn2val((const char *)&data[0], 16, 8);
                btdm_host_send_vendor_cmd(0x02, 4, (void *)&addr);
            }
            printf("OK\r\n");
            break;
        case 'D':
            {
                uint32_t buffer[2];
                buffer[0] = ascii_strn2val((const char *)&data[0], 16, 8);
                buffer[1] = ascii_strn2val((const char *)&data[9], 16, 8);
                btdm_host_send_vendor_cmd(0x03, 8, (void *)&buffer[0]);
            }
            printf("OK\r\n");
            break;
        case 'E':
            {
                btdm_host_send_vendor_cmd(0x11, 0, NULL);
            }
            printf("OK\r\n");
            break;
        case 'G':
            printf("hello world!\r\n");
            break;
        case 'H':
            printf("VAL: 0x%08x.\r\n", *(volatile uint32_t *)ascii_strn2val((const char *)&data[0], 16, 8));
            break;
        case 'I':
            *(volatile uint32_t *)ascii_strn2val((const char *)&data[0], 16, 8) = ascii_strn2val((const char *)&data[9], 16, 8);
            printf("OK\r\n");
            break;
        case 'J':
            printf("OOL VAL: 0x%02x.\r\n", ool_read(ascii_strn2val((const char *)&data[0], 16, 2)));
            break;
        case 'K':
            ool_write(ascii_strn2val((const char *)&data[0], 16, 2), ascii_strn2val((const char *)&data[3], 16, 2));
            printf("OK\r\n");
            break;
        case 'L':
            printf("VAL: 0x%02x.\r\n", *(volatile uint8_t *)(ascii_strn2val((const char *)&data[0], 16, 8)));
            break;
        case 'M':
            *(volatile uint8_t *)(ascii_strn2val((const char *)&data[0], 16, 8)) = ascii_strn2val((const char *)&data[9], 16, 2);
            printf("OK\r\n");
            break;
//        case 'P':
//            co_printf("VAL: 0x%02x.\r\n", *(uint8_t *)(MODEM_BASE + ascii_strn2val((const char *)&data[0], 16, 2)));
//            break;
//        case 'Q':
//            *(uint8_t *)(MODEM_BASE + ascii_strn2val((const char *)&data[0], 16, 2)) = ascii_strn2val((const char *)&data[3], 16, 2);
//            co_printf("OK\r\n");
//            break;
//        case 'S':
//            co_printf("VAL: 0x%02x.\r\n", frspim_rd(FR_SPI_RF_COB_CHAN, ascii_strn2val((const char *)&data[0], 16, 2), 1));
//            break;
//        case 'T':
//            frspim_wr(FR_SPI_RF_COB_CHAN, ascii_strn2val((const char *)&data[0], 16, 2), 1, ascii_strn2val((const char *)&data[3], 16, 2));
//            co_printf("OK\r\n");
//            break;
        case 'U':
            {
                uint32_t *ptr = (uint32_t *)(ascii_strn2val((const char *)&data[0], 16, 8) & (~3));
                uint8_t count = ascii_strn2val((const char *)&data[9], 16, 2);
                uint32_t *start = (uint32_t *)((uint32_t)ptr & (~0x0f));
                for(uint8_t i=0; i<count;) {
                    if(((uint32_t)start & 0x0c) == 0) {
                        printf("0x%08x: ", (uint32_t)start);
                    }
                    if(start < ptr) {
                        printf("        ");
                    }
                    else {
                        i++;
                        printf("%08x", *start);
                    }
                    if(((uint32_t)start & 0x0c) == 0x0c) {
                        printf("\r\n");
                    }
                    else {
                        printf(" ");
                    }
                    start++;
                }
            }
            break;
        case 'V':
            flash_erase(QSPI0, ascii_strn2val((const char *)&data[0], 16, 8), ascii_strn2val((const char *)&data[9], 16, 8));
            break;
        default:
            break;
    }
}

BtRemoteDevice*         tmp_remDev;
BtHandler devHandler;
void TestEventHandler(const BtEvent* event)
{
    printf("test event=%d,%d\r\n",event->eType,event->errCode);
    if(event->eType == 55){
        if(event->errCode == 6){
            //key missing
        }
    }
}
static void app_at_recv_cmd_B(uint8_t sub_cmd, uint8_t *data)
{
    struct gap_ble_addr peer_addr;
    BD_ADDR addr;
    BtStatus status;

    switch(sub_cmd) {
        case 'A':
            // AT#BA00
            app_ble_advertising_start(ascii_strn2val((const char *)&data[0], 16, 2));
            break;
        case 'B':
            // AT#BB01
            app_ble_advertising_stop(ascii_strn2val((const char *)&data[0], 16, 2));
            break;
        case 'C':
            app_ble_scan_start();
            break;
        case 'D':
            app_ble_scan_stop();
            break;
        case 'E':
            // AT#BE0123456789ab_01
            peer_addr.addr.addr[5] = ascii_strn2val((const char *)&data[0], 16, 2);
            peer_addr.addr.addr[4] = ascii_strn2val((const char *)&data[2], 16, 2);
            peer_addr.addr.addr[3] = ascii_strn2val((const char *)&data[4], 16, 2);
            peer_addr.addr.addr[2] = ascii_strn2val((const char *)&data[6], 16, 2);
            peer_addr.addr.addr[1] = ascii_strn2val((const char *)&data[8], 16, 2);
            peer_addr.addr.addr[0] = ascii_strn2val((const char *)&data[10], 16, 2);
            peer_addr.addr_type = ascii_strn2val((const char *)&data[13], 16, 2);
            app_ble_conn_start(&peer_addr);
            break;
        case 'F':
            app_ble_conn_stop();
            break;
        case 'H':
            ME_Inquiry(BT_IAC_GIAC, 5, 5);
            break;
        case 'I':
            ME_CancelInquiry();
            break;

        case 'K':
        {
            BtSniffInfo info = {0x08,0x08,0x02,0x01};
            ME_StartSniff(last_rem_dev,&info);        
        }
        break;
        
        case 'L':
            ME_StopSniff(last_rem_dev);
            break;
        case 'M':
        {
            BtLinkPolicy policy = ascii_strn2val((const char*)&data[0],16,2);
            ME_SetLinkPolicy(last_rem_dev,policy);
        }
        break;
        
        case 'O':
        {
            addr.A[0] = ascii_strn2val((const char*)&data[0],16,2);
            addr.A[1] = ascii_strn2val((const char*)&data[2],16,2);
            addr.A[2] = ascii_strn2val((const char*)&data[4],16,2);
            addr.A[3] = ascii_strn2val((const char*)&data[6],16,2);
            addr.A[4] = ascii_strn2val((const char*)&data[8],16,2);
            addr.A[5] = ascii_strn2val((const char*)&data[10],16,2);
//            ME_InitHandler(&devHandler);
//            devHandler.callback = TestEventHandler;
//            status = ME_CreateLink(&devHandler,&addr,0,&tmp_remDev); 
            
//            status = CMGR_CreateDataLink(&HID_Channel.cmgrHandler, &addr);
            status = HID_OpenConnection(&HID_Channel, &addr);
            printf("status = %d\r\n",status);            
        }
        break;
        
        case 'P':
            ME_DisconnectLink(&globalHandler,tmp_remDev);
            break;
        case 'Q':
            status = ME_CancelCreateLink(&globalHandler,tmp_remDev);
            printf("status = %d\r\n",status);
            break;
        case 'R':
            status = SEC_AuthenticateLink(&devHandler,tmp_remDev);
            printf("status = %d\r\n",status);
            break;
        case 'S':
            //force disconnect
            status = ME_ForceDisconnectLinkWithReason(NULL,last_rem_dev,BEC_USER_TERMINATED,TRUE);
            printf("status = %d\r\n",status);
            break;
//        case 'T':
//            HID_OpenCtrlChnl(&HID_Channel);
//            break;
//        case 'U':
//            HID_OpenIntrChnl(&HID_Channel);
//            break;
        case 'V':
            HID_CloseConnection(&HID_Channel);
            break;
        case 'W':
//            CMGR_SetMasterRole(&HID_Channel.cmgrHandler,true);
            break;
        case 'X':
        {
            static bool rtc_run_flag = false;
            static bool init_flag = false;
            
            if (rtc_run_flag == false)
            {
                rtc_init(0);
                rtc_AlarmStart_ms(AlARM_A, 5);
                rtc_run_flag = true;
                printf("Start rtc\r\n");
            }
            else
            {
                rtc_AlarmDisable(AlARM_A);
                rtc_run_flag = false;
                extern uint32_t hid_send_cnt;
                printf("Stop rtc,%d\r\n",hid_send_cnt);
            }        
        }
        break;
    }
    
    printf("OK\r\n");
}

extern HidChannel HID_Channel;
static void app_at_recv_cmd_H(uint8_t sub_cmd, uint8_t *data)
{
    switch(sub_cmd) {
        case 'A'://左移
        {
            HidInterrupt *Interrupt = (HidInterrupt*)btdm_malloc(sizeof(HidInterrupt));
            
            Interrupt->reportType = HID_REPORT_INPUT;
            Interrupt->dataLen = 4;
            Interrupt->data = (uint8_t *)btdm_malloc(Interrupt->dataLen);

            Interrupt->data[0] = 0x01;
            Interrupt->data[1] = 0xF1;
            Interrupt->data[2] = 0x00;
            Interrupt->data[3] = 0x00;
            
            HID_SendInterrupt(&HID_Channel, Interrupt);
        }
            break;
        case 'B'://右移
        {
            HidInterrupt *Interrupt = (HidInterrupt*)btdm_malloc(sizeof(HidInterrupt));
            
            Interrupt->reportType = HID_REPORT_INPUT;
            Interrupt->dataLen = 4;
            Interrupt->data = (uint8_t *)btdm_malloc(Interrupt->dataLen);

            Interrupt->data[0] = 0x01;
            Interrupt->data[1] = 0x0F;
            Interrupt->data[2] = 0x00;
            Interrupt->data[3] = 0x00;
            
            HID_SendInterrupt(&HID_Channel, Interrupt);
        }
            break;
        
        case 'C': //下移
        {  
            HidInterrupt *Interrupt = (HidInterrupt*)btdm_malloc(sizeof(HidInterrupt));
            
            Interrupt->reportType = HID_REPORT_INPUT;
            Interrupt->dataLen = 4;
            Interrupt->data = (uint8_t *)btdm_malloc(Interrupt->dataLen);

            Interrupt->data[0] = 0x02;
            Interrupt->data[1] = 0x00;
            Interrupt->data[2] = 0x0F;
            Interrupt->data[3] = 0x00;
            
            HID_SendInterrupt(&HID_Channel, Interrupt);
        }
        break;
        
        case 'D': //上移
        {
            HidInterrupt *Interrupt = (HidInterrupt*)btdm_malloc(sizeof(HidInterrupt));
            
            Interrupt->reportType = HID_REPORT_INPUT;
            Interrupt->dataLen = 4;
            Interrupt->data = (uint8_t *)btdm_malloc(Interrupt->dataLen);

            Interrupt->data[0] = 0x02;
            Interrupt->data[1] = 0x00;
            Interrupt->data[2] = 0xF1;
            Interrupt->data[3] = 0x00;
            
            HID_SendInterrupt(&HID_Channel, Interrupt);
        }
        break;
        
        case 'E': //上滚
        {
            HidInterrupt *Interrupt = (HidInterrupt*)btdm_malloc(sizeof(HidInterrupt));
            
            Interrupt->reportType = HID_REPORT_INPUT;
            Interrupt->dataLen = 4;
            Interrupt->data = (uint8_t *)btdm_malloc(Interrupt->dataLen);

            Interrupt->data[0] = 0x03;
            Interrupt->data[1] = 0x00;
            Interrupt->data[2] = 0x00;
            Interrupt->data[3] = 0x0F;
            
            HID_SendInterrupt(&HID_Channel, Interrupt);
        }
            break;
        
        case 'F': //下滚
        {
            HidInterrupt *Interrupt = (HidInterrupt*)btdm_malloc(sizeof(HidInterrupt));
            
            Interrupt->reportType = HID_REPORT_INPUT;
            Interrupt->dataLen = 4;
            Interrupt->data = (uint8_t *)btdm_malloc(Interrupt->dataLen);

            Interrupt->data[0] = 0x03;
            Interrupt->data[1] = 0x00;
            Interrupt->data[2] = 0x00;
            Interrupt->data[3] = 0xF1;
            
            HID_SendInterrupt(&HID_Channel, Interrupt);
        }
            break;
        
        case 'H':
        {
            //左移
            uint8_t hid_data[4];
            hid_data[0] = ascii_strn2val((const char*)&data[0],16,2);
            hid_data[1] = ascii_strn2val((const char*)&data[2],16,2);
            hid_data[2] = ascii_strn2val((const char*)&data[4],16,2);
            hid_data[3] = ascii_strn2val((const char*)&data[6],16,2);
            printf("HID_DATA : %02x-%02x-%02x-%02x\r\n",hid_data[0],hid_data[1],hid_data[2],hid_data[3]);
//            HidInterrupt *Interrupt = pvPortMalloc(sizeof(HidInterrupt));
            HidInterrupt *Interrupt = (HidInterrupt*)btdm_malloc(sizeof(HidInterrupt));
            
            Interrupt->reportType = HID_REPORT_INPUT;
            Interrupt->dataLen = 4;
            Interrupt->data = (uint8_t *)btdm_malloc(Interrupt->dataLen);
            
//            memcmp((Interrupt->data ),hid_data,4);
            
            Interrupt->data[0] = hid_data[0];
            Interrupt->data[1] = hid_data[1];
            Interrupt->data[2] = hid_data[2];
            Interrupt->data[3] = hid_data[3];
            
            printf("HID state: %d\r\n",HID_Channel.state);
            
            printf("Interrput0:\r\n");
            for(uint8_t i =0 ; i< Interrupt->dataLen; i++)
                printf(" %02x",Interrupt->data[i]);
            printf("\r\n");
            
            HID_SendInterrupt(&HID_Channel, Interrupt);
        }
        break;
    }
    printf("OK\r\n");
}

void app_at_cmd_recv_handler(uint8_t *data, uint16_t length)
{
    switch(data[0])
    {
        case 'A':
            app_at_recv_cmd_A(data[1], &data[2]);
            break;
        case 'B':
            app_at_recv_cmd_B(data[1], &data[2]);
            break;
        case 'H':
            app_at_recv_cmd_H(data[1], &data[2]);
            break;
        default:
            break;
    }
}

static void app_at_recv_c(uint8_t c)
{
    switch(at_recv_state)
    {
        case 0:
            if(c == 'A')
            {
                at_recv_state++;
            }
            break;
        case 1:
            if(c == 'T')
                at_recv_state++;
            else
                at_recv_state = 0;
            break;
        case 2:
            if(c == '#')
                at_recv_state++;
            else
                at_recv_state = 0;
            break;
        case 3:
            at_recv_buffer[at_recv_index++] = c;
            if((c == '\n')
               ||(at_recv_index >= AT_RECV_MAX_LEN))
            {
                struct app_task_event *event;
                event = app_task_event_alloc(APP_TASK_EVENT_AT_CMD, at_recv_index, false);
                if(event) {
                    memcpy(event->param, at_recv_buffer, at_recv_index);
                    app_task_event_post(event, false);
                }
                at_recv_state = 0;
                at_recv_index = 0;
            }
            break;
    }
}

void app_at_rx_done(struct __UART_HandleTypeDef *handle)
{
    app_at_recv_c(app_at_recv_char);
    if (handle) {
        uart_receive_IT(handle, &app_at_recv_char, 1);
    }
}

void app_at_init(struct __UART_HandleTypeDef *handle)
{
    uart_receive_IT(handle, &app_at_recv_char, 1);
}
