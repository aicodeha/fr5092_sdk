#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>

#include "btdm_host.h"

#include "me_api.h"
#include "hid_api.h"
#include "app_hid_sdp.h"

#include "app_config.h"
#include "app_bt.h"
#include "spp_api.h"
#include "fdb_app.h"

#ifndef LOG_ENABLE
#define LOG_ENABLE
#endif
#include "co_log.h"

#include "app_hid_sdp.h"

#ifdef LOG_LOCAL_LEVEL
#undef LOG_LOCAL_LEVEL
#endif
#define LOG_LOCAL_LEVEL             LOG_LEVEL_INFO

#define NUM_STREAMS     4

#define max(a, b)   ((a) > (b) ? (a) : (b))
#define min(a, b)   ((a) > (b) ? (b) : (a))

const BtAccessModeInfo access_mode_nc = {
    .inqInterval = 0x800,
    .inqWindow = 0x12,
    .pageInterval = 0x800,
    .pageWindow = 0x12,
};

static BtHandler securityHandler;
BtHandler globalHandler;
static BtSecurityParms secParms;

HidChannel HID_Channel;
SppDev spp_dev;

BtRemoteDevice *last_rem_dev;

static void security_event_handler(const BtEvent *event)
{
    //BtDeviceContext  *bdc;
    
    switch(event->eType) {
        case BTEVENT_PIN_REQ:
            SEC_SetPin(event->p.remDev, (const uint8_t *)"0000", 4, BPT_SAVE_TRUSTED);
            break;
        case BTEVENT_AUTHORIZATION_REQ:
            SEC_Authorize(event->p.remDev, TRUE, TRUE);
            break;
        //case BTEVENT_PAIRING_COMPLETE:
        //    bdc = DS_FindDevice(&event->p.pairingInfo.remDev->bdAddr);
        //    break;
        default:
            //co_printf("SecurityEventHandler: event--0x%02x is not implemented.\r\n", event->eType);
            break;
    }
}

static void me_callback(const BtEvent *event)
{
    printf("me callback %d,err=%d\r\n",event->eType,event->errCode);
    switch (event->eType) {
        case BTEVENT_HCI_INITIALIZED:
            break;
        
        case BTEVENT_INQUIRY_CANCELED:
            break;
        
        case BTEVENT_INQUIRY_RESULT:
            printf("inq result: %x\r\n",event->p.inqResult.classOfDevice);
            printf("addr:0x%02x%02x%02x%02x%02x%02x\r\n",event->p.inqResult.bdAddr.A[0],event->p.inqResult.bdAddr.A[1],event->p.inqResult.bdAddr.A[2],
                    event->p.inqResult.bdAddr.A[3],event->p.inqResult.bdAddr.A[4],event->p.inqResult.bdAddr.A[5]);
            break;
        
        case BTEVENT_INQUIRY_COMPLETE:
            break;
            
        case BTEVENT_LINK_CONNECT_IND:
//            *(volatile uint8_t *)(0x200013ac+0x33) = 1;
            if(event->errCode == BEC_NO_ERROR){
                last_rem_dev = event->p.remDev;
            }
            break;

        case BTEVENT_LINK_CONNECT_CNF:
            if(event->errCode == BEC_NO_ERROR){
                last_rem_dev = event->p.remDev;
            }
            break;
            
        case BTEVENT_LINK_DISCONNECT:
            last_rem_dev = NULL;
            break;

        case BTEVENT_ACCESSIBLE_CHANGE:
            printf("access state = %d\r\n",event->p.aMode);
            break;

        case BTEVENT_MODE_CHANGE:
            if(event->p.modeChange.curMode == 0){
                printf("Active Mode.\r\n");
            }else{
                printf("Sniff Mode.\r\n");
            }
            break;
            
        case BTEVENT_ROLE_CHANGE:
            printf("role = %d\r\n",event->p.roleChange.newRole);
            break;
        case BTEVENT_AUTHENTICATED:
            if(event->errCode == BEC_MISSING_KEY)
                flashdb_del(FDB_KEY_BT_LINKKEY);
            break;
        default:
            break;
    }
}


void spp_callback(SppDev *locDev, SppCallbackParms *Info)
{
    switch(Info->event) {
        case SPP_EVENT_REMDEV_CONNECTED:
            printf("spp connected\r\n");
            break;
        case SPP_EVENT_REMDEV_DISCONNECTED:
            printf("spp disconnected\r\n");
            break;
        case SPP_EVENT_SEND_COMPLETE:
            printf("spp send complete\r\n");
            break;
        case SPP_EVENT_DATA_IND:
        {
            fputc('C',NULL);
//            printf("recvive data\r\n");
//            for(uint16_t i =0; i< Info->p.pkt->dataLen;i++)
//                printf(" %x\r\n",Info->p.pkt->data[i]);
//            printf("\r\n");
        }break;
    }
}
extern uint32_t hid_send_cnt;
void hid_callback(HidChannel *Channel, HidCallbackParms *event)
{
    //printf("hid_callback:%d,%x\r\n",event->event,Channel->cmgrHandler.flags);
    switch (event->event) {
        case  HIDEVENT_OPEN_IND:
            HID_AcceptConnection(&HID_Channel);
            break;
        case  HIDEVENT_OPEN:
            printf("Channel opened\r\n");
            break;
        case  HIDEVENT_CLOSE_IND:
            break;
        case HIDEVENT_CLOSED:
            break;
        case  HIDEVENT_TRANSACTION_IND:
            {
                HidTransaction *Trans;
            
                Trans = (void *)btdm_malloc(sizeof(HidTransaction));
                memcpy((void *)Trans,event->ptrs.trans,sizeof(HidTransaction));
            
                Trans->resultCode = HID_RESULT_SUCCESS;
                Trans->type = HID_TRANS_SET_PROTOCOL_RSP; 
                HID_DeviceSetProtocolRsp(&HID_Channel, Trans);
            }
            break;
        case  HIDEVENT_TRANSACTION_RSP:
            break;
        case  HIDEVENT_TRANSACTION_COMPLETE:
            btdm_free((void *)(event->ptrs.trans));
            break;
        case  HIDEVENT_INTERRUPT:
            break;
        case  HIDEVENT_INTERRUPT_COMPLETE:
            if(hid_send_cnt > 0)
                hid_send_cnt --;
            btdm_free((void*)event->ptrs.intr->data);
            btdm_free((event->ptrs.intr));
            break;
        
        default:
        break;
                 
    }
}

void app_bt_init(void)
{
    #define EIR_DATA_SIZE 100
    uint8_t eir_data[EIR_DATA_SIZE];
    uint8_t index = 0;
    printf("app bt init\r\n");
    ME_InitHandler(&securityHandler);
    securityHandler.callback = security_event_handler;
    SEC_RegisterPairingHandler(&securityHandler);
    SEC_RegisterAuthorizeHandler(&securityHandler);

    /* Set our promiscuous link policies */
    ME_SetDefaultLinkPolicy(((BLP_MASTER_SLAVE_SWITCH|BLP_SNIFF_MODE)&(~BLP_MASK)), 
                                        ((BLP_MASTER_SLAVE_SWITCH|BLP_SNIFF_MODE)&(~BLP_MASK)));

    ME_SetLocalDeviceName((const uint8_t *)"FR30xx_HID", sizeof("FR30xx_HID"));
    memset(&eir_data[0],0,EIR_DATA_SIZE);
    eir_data[index++] = sizeof("FR30xx_HID") + 1;
    eir_data[index++] = 0x09;
    memcpy(&(eir_data[index]),"FR30xx_HID",sizeof("FR30xx_HID"));
    ME_SetExtInquiryRsp(0x01,eir_data,sizeof("FR30xx_HID")+1);

    SEC_SetBondingMode(GENERAL_BONDING);
    SEC_SetIoCapabilities(IO_NO_IO);
    ME_InitHandler(&(globalHandler));
    globalHandler.callback = me_callback;
    ME_RegisterGlobalHandler(&globalHandler);
//    ME_SetEventMask(&globalHandler, (BEM_ACCESSIBLE_CHANGE  |
//                                        BEM_LINK_CONNECT_CNF   |
//                                        BEM_LINK_CONNECT_IND   |
//                                        BEM_LINK_DISCONNECT    |
//                                        BEM_ROLE_CHANGE     |
//                                        BEM_MODE_CHANGE     |
//                                        BEM_INQUIRY_COMPLETE    |
//                                        BEM_INQUIRY_RESULT  |
//                                        BEM_INQUIRY_CANCELED    |
//                                        BEM_AUTHENTICATED));
    ME_SetEventMask(&globalHandler, BEM_ALL_EVENTS);
    secParms.level = (BSL_SECURITY_L2_IN | BSL_SECURITY_L2_OUT);//HF_SECURITY_SETTINGS;
    secParms.pinLen = 4;
    
    ME_SetClassOfDevice( COD_CAPTURING 
                   | COD_MAJOR_PERIPHERAL 
                   | COD_MINOR_PERIPH_POINTING);
    
    HID_RegDevice(&HID_Channel, hid_callback);
                       
    //spp_register(&spp_dev, &secParms, SPP_SERVER_PORT, spp_callback);

    ME_SetAccessibleModeC(BAM_NOT_ACCESSIBLE, &access_mode_nc);
    ME_SetAccessibleModeNC(BAM_GENERAL_ACCESSIBLE, &access_mode_nc);
    printf("app bt init end\r\n");
}

