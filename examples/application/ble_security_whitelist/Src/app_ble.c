#include <string.h>

#include "co_log.h"

#include "gap_api.h"
#include "gatt_api.h"
#include "fdb_app.h"
#include "FreeRTOS.h"
#include "task.h"
#include "timers.h"
#include "portable.h"
#include "btdm_mem.h"

//#define WL_ROLE_MASTER
#define WL_ROLE_SLAVE

#ifdef WL_ROLE_SLAVE

#define SP_SVC_UUID              0xFFF0
#define SP_CHAR1_UUID            0xFFF3
#define SP_CHAR2_UUID            {0xba, 0x5c, 0xFF, 0xF4, 0x04, 0xa3, 0x40, 0x71, 0xa0, 0xb5, 0x35, 0x85, 0x3e, 0xb0, 0x83, 0x07}

enum
{
    SP_IDX_SERVICE,

    SP_IDX_CHAR1_DECLARATION,
    SP_IDX_CHAR1_VALUE,
    SP_IDX_CHAR1_CFG,
    SP_IDX_CHAR1_USER_DESCRIPTION,

    SP_IDX_CHAR2_DECLARATION,
    SP_IDX_CHAR2_VALUE,
    SP_IDX_CHAR2_USER_DESCRIPTION,

    SP_IDX_NB,
};

// Simple GATT Profile Service UUID: 0xFFF0
static const uint8_t sp_svc_uuid[]   = UUID16_ARR(SP_SVC_UUID);

/******************************* Characteristic 1 defination *******************************/
// Characteristic 1 UUID: 0xFFF3
// Characteristic 1 data
#define SP_CHAR1_VALUE_LEN  20
uint8_t sp_char1_value[SP_CHAR1_VALUE_LEN] = {0};

#define SP_CHAR1_USER_DESC_LEN  17
char sp_char1_user_desc_data[] = "Characteristic 1";

uint8_t desc_data[2] = {0};

/******************************* Characteristic 2 defination *******************************/
// Characteristic 2 UUID: 0xBA5C-FFF4-04A3-4071-A0B5-3585-3EB0-8307
// Characteristic 2 data
#define SP_CHAR2_VALUE_LEN  5
uint8_t sp_char2_value[SP_CHAR2_VALUE_LEN] = {0x11, 0x22, 0x33, 0x44, 0x55};

#define SP_CHAR2_USER_DESC_LEN  17
char sp_char2_user_desc_data[] = "Characteristic 2";

static const gatt_attribute_t simple_profile_att_table[] = 
{
    // Simple gatt Service Declaration
    [SP_IDX_SERVICE]                        =   {
        { UUID_SIZE_2, UUID16_ARR(GATT_PRIMARY_SERVICE_UUID) },     /* UUID */
        GATT_PROP_READ,                                             /* Permissions */
        UUID_SIZE_2,                                                /* Max size of the value */     /* Service UUID size in service declaration */
        (uint8_t*)sp_svc_uuid,                                      /* Value of the attribute */    /* Service UUID value in service declaration */
    },

    /******************************* Characteristic 1 defination *******************************/
    // Characteristic 1 Declaration
    [SP_IDX_CHAR1_DECLARATION]          =   {
        { UUID_SIZE_2, UUID16_ARR(GATT_CHARACTER_UUID) },           /* UUID */
        GATT_PROP_READ,                                             /* Permissions */
        0,                                                          /* Max size of the value */
        NULL,                                                       /* Value of the attribute */
    },
    // Characteristic 1 Value
    [SP_IDX_CHAR1_VALUE]                =   {
        { UUID_SIZE_2, UUID16_ARR(SP_CHAR1_UUID) },                     /* UUID */
        GATT_PROP_NOTI | GATT_PROP_WRITE_REQ | GATT_PROP_WRITE_AUTHEN,  /* Permissions */
        SP_CHAR1_VALUE_LEN,                                             /* Max size of the value */
        NULL,                                                           /* Value of the attribute */    /* Can assign a buffer here, or can be assigned in the application by user */
                                                                        /* When the buffer is null, if a read request is received, 
                                                                        * the lower layer will report a read event to the gatt callback. 
                                                                        * The user must assign a value to the data pointer in the callback event 
                                                                        * to reply to the read request 
                                                                        */
    },      

    // Characteristic 1 client characteristic configuration
    [SP_IDX_CHAR1_CFG]                  =   {
        { UUID_SIZE_2, UUID16_ARR(GATT_CLIENT_CHAR_CFG_UUID) },     /* UUID */
        GATT_PROP_READ | GATT_PROP_WRITE_REQ,                       /* Permissions */
        2,                                                          /* Max size of the value */
        desc_data,                                                  /* Value of the attribute */    /* Can assign a buffer here, or can be assigned in the application by user */
    },

    // Characteristic 1 User Description
    [SP_IDX_CHAR1_USER_DESCRIPTION]     =   {
        { UUID_SIZE_2, UUID16_ARR(GATT_CHAR_USER_DESC_UUID) },      /* UUID */
        GATT_PROP_READ | GATT_PROP_READ_AUTHEN,                     /* Permissions */
        SP_CHAR1_USER_DESC_LEN,                                     /* Max size of the value */
        (uint8_t *)sp_char1_user_desc_data,                         /* Value of the attribute */
    },

    /******************************* Characteristic 2 defination *******************************/
    // Characteristic 2 Declaration
    [SP_IDX_CHAR2_DECLARATION]          =   {
        { UUID_SIZE_2, UUID16_ARR(GATT_CHARACTER_UUID) },           /* UUID */
        GATT_PROP_READ,                                             /* Permissions */
        0,                                                          /* Max size of the value */
        NULL,                                                       /* Value of the attribute */
    },

    // Characteristic 2 Value
    [SP_IDX_CHAR2_VALUE]                =   {
        { UUID_SIZE_16, SP_CHAR2_UUID },                 /* UUID */
        GATT_PROP_READ ,                                            /* Permissions */
        SP_CHAR2_VALUE_LEN,                                         /* Max size of the value */
        sp_char2_value,                                             /* Value of the attribute */    /* Can assign a buffer here, or can be assigned in the application by user */
                                                                    /* When the buffer is null, if a read request is received, 
                                                                     * the lower layer will report a read event to the gatt callback. 
                                                                     * The user must assign a value to the data pointer in the callback event 
                                                                     * to reply to the read request 
                                                                     */
    },      

    // Characteristic 2 User Description
    [SP_IDX_CHAR2_USER_DESCRIPTION]     =   {
        { UUID_SIZE_2, UUID16_ARR(GATT_CHAR_USER_DESC_UUID) },      /* UUID */
        GATT_PROP_READ,                                             /* Permissions */
        SP_CHAR2_USER_DESC_LEN,                                     /* Max size of the value */
        (uint8_t *)sp_char2_user_desc_data,                         /* Value of the attribute */
    },
};

uint8_t service_id;
void app_ble_start_advertising(void);

static adv_handle adv;
static gap_adv_param_t adv_param = {
    .own_addr_type = GAP_ADDR_TYPE_STATIC,
    .adv_mode = GAP_ADV_MODE_UNDIRECT,
    .disc_mode = GAP_ADV_DISC_MODE_GEN_DISC,
    .adv_chnl_map = GAP_ADV_CHAN_ALL,
    .filt_policy = GAP_ADV_FILTER_SCAN_ANY_CON_ANY, //Policy for filtering scanning or connection requests from peer devices
    .phy_mode = GAPM_PHY_TYPE_LE_1M,
    .adv_intv_min = 40,  //advertising min interval, in unit of 0.625ms
    .adv_intv_max = 40,  //advertising max interval, in unit of 0.625ms
};

/*
 *  Advertising data
*/
static uint8_t adv_data[] = {
    /* gatt service information */
    0x03,                                //length of this AD
    GAP_ADVTYPE_16BIT_MORE,              //16bit service uuid AD type
    0xff, 0xf0,                          //value.service uuid:0xFFF0

    /* local device name information */
    0x14,                                                                           //length of this AD
    GAP_ADVTYPE_LOCAL_NAME_COMPLETE,                                                //complete name AD type
    '3','0','x','x','_','B','l','e','_','P','e','r','i','p','h','r','e','a','l',    //value.local device name 
};

/*
 *  Advertising scan response data
*/
static uint8_t adv_scan_rsp_data[] = {
    /* local device name information */
    0x14,                                                                           //length of this AD
    GAP_ADVTYPE_LOCAL_NAME_COMPLETE,                                                //complete name AD type
    '3','0','x','x','_','B','l','e','_','P','e','r','i','p','h','r','e','a','l',    //value.local device name 
};
#endif

#ifdef WL_ROLE_MASTER
static gap_scan_param_t scan_param = {
    .scan_type = GAP_SCAN_TYPE_GEN_DISC,
    .own_addr_type = GAP_ADDR_TYPE_STATIC,
    .scan_intv = 40,
    .scan_window = 30,
    .phy_mode = GAP_PHY_TYPE_LE_1M,
    .duration = 0,
    .dup_filt_pol = 0,
};
#endif

static uint32_t local_pin_code = 123456;
static struct gap_ble_addr peer_device; 

static uint16_t gap_callback(struct gap_event *event)
{
//    printf("gap_callback: type = %d\r\n", event->type);

    switch(event->type) {   
    case GATT_EVT_PROFILE_ADDED:
        {
            printf("gap_callback: GATT_EVT_PROFILE_ADDED: 0x%02X\r\n", event->param.profile_added_status);
            #ifdef WL_ROLE_SLAVE
            /* service profile has been added successfully, then the advertising can be started */
            app_ble_start_advertising();
            #endif
        }
        break;
#ifdef WL_ROLE_SLAVE
    case GAP_EVT_ADV_SET_PARAM:
        printf("adv param set: 0x%02X\r\n", event->param.adv_set_param.status);
        break;

    case GAP_EVT_ADV_SET_ADV_DATA:
        printf("adv data set: 0x%02X\r\n", event->param.adv_set_adv_data.status);
        break;

    case GAP_EVT_ADV_SET_SCAN_RSP:
        printf("adv scan rsp data set: 0x%02X\r\n", event->param.adv_set_scan_rsp.status);
        break;

    case GAP_EVT_ADV_START:
        printf("adv start :0x%02X\r\n", event->param.adv_start.status);
        break;
    case GAP_EVT_ADV_END:
        printf("adv end: 0x%02X\r\n", event->param.adv_end.status);
        break;
    
    case GAP_EVT_SLAVE_CONNECT:
        {
            printf("slave connect[%d], connect num: %d\r\n", event->param.connect.conidx, gap_get_connect_num());
            gatt_mtu_exchange_req(service_id, event->param.connect.conidx, 247);
            printf("addr:0x%02X%02X%02X%02X%02X%02X, addr_type:%d\r\n", event->param.connect.peer_addr.addr.addr[5],
                                                                        event->param.connect.peer_addr.addr.addr[4],
                                                                        event->param.connect.peer_addr.addr.addr[3],
                                                                        event->param.connect.peer_addr.addr.addr[2],
                                                                        event->param.connect.peer_addr.addr.addr[1],
                                                                        event->param.connect.peer_addr.addr.addr[0],
                                                                        event->param.connect.peer_addr.addr_type);
                                                                    
            memcpy((void *)&peer_device, (void *)&event->param.connect.peer_addr, sizeof(struct gap_ble_addr));

            if(!gap_get_bond_status(event->param.connect.conidx))
            {
                /* If it has not been bonded to the peer device, send a bond request */
                printf("not bond with peer device, conidx:%d\r\n", event->param.connect.conidx);
                gap_security_req(event->param.connect.conidx);
            }
        }
        break;
    
#endif  

#ifdef WL_ROLE_MASTER
    /* result of gap_scan_start(), Report advertising data or scan response data*/
    case GAP_EVT_ADV_REPORT:
        {
            printf("adv report, addr:0x%02X%02x%02X%02x%02X%02x, addr_type:%d, rssi:%d. evt_type:%d\r\n", 
                                                                event->param.adv_rpt->addr.addr.addr[5],
                                                                event->param.adv_rpt->addr.addr.addr[4],
                                                                event->param.adv_rpt->addr.addr.addr[3],
                                                                event->param.adv_rpt->addr.addr.addr[2],
                                                                event->param.adv_rpt->addr.addr.addr[1],
                                                                event->param.adv_rpt->addr.addr.addr[0],
                                                                event->param.adv_rpt->addr.addr_type,
                                                                event->param.adv_rpt->rssi,
                                                                event->param.adv_rpt->evt_type);
            uint8_t adv_name[30];
            bool have_name_ad_type = false;
            uint8_t AD_LEN = 0;
            uint8_t AD_TYPE = 0;
            uint8_t offset = 0;

            /*
             * excute adv name
             * AD structure:  Length | AD_type | Value 
            */
            while(offset < event->param.adv_rpt->length)
            {
                AD_LEN = event->param.adv_rpt->data[offset];
                AD_TYPE = event->param.adv_rpt->data[offset + 1];
                offset += (AD_LEN + 1); //Next AD structure
                if(AD_TYPE == GAP_ADVTYPE_LOCAL_NAME_COMPLETE || AD_TYPE == GAP_ADVTYPE_LOCAL_NAME_SHORT)
                {
                    have_name_ad_type = true;
                    offset -= (AD_LEN + 1); //Current AD structure
                    memset(adv_name, 0, 30);
                    memcpy(adv_name, &event->param.adv_rpt->data[offset + 1 + 1], AD_LEN - 1);
                    break;
                }
            }

            if(have_name_ad_type)
            {
                char periphreal_name[] = "HONOR 80 GT";
                if(!memcmp((void *)adv_name, (void *)periphreal_name, sizeof(periphreal_name) - 1))
                {
                    gap_scan_stop();

                    gap_conn_param_t conn_param;
                    memcpy(&conn_param.peer_addr.addr, &event->param.adv_rpt->addr.addr, 6);
                    conn_param.peer_addr.addr_type = event->param.adv_rpt->addr.addr_type;
                    conn_param.own_addr_type = GAP_ADDR_TYPE_STATIC;
                    conn_param.conn_intv_max = 8;
                    conn_param.conn_intv_min = 8;
                    conn_param.slave_latency = 0;
                    conn_param.supervision_to = 500;
                    conn_param.scan_intv = 40;
                    conn_param.scan_window = 40;
                    conn_param.phy_mode = GAP_PHY_TYPE_LE_1M;
                    conn_param.ce_len_max = 2;
                    conn_param.ce_len_min = 2;
                    gap_conn_start(&conn_param);       
                }
            }
        }
        break;
    
    case GAP_EVT_MASTER_CONNECT:
        {
            printf("master connect[%d], connect num: %d\r\n", event->param.connect.conidx, gap_get_connect_num());
            printf("addr:0x%02X%02X%02X%02X%02X%02X, addr_type:%d\r\n", event->param.connect.peer_addr.addr.addr[5],
                                                                        event->param.connect.peer_addr.addr.addr[4],
                                                                        event->param.connect.peer_addr.addr.addr[3],
                                                                        event->param.connect.peer_addr.addr.addr[2],
                                                                        event->param.connect.peer_addr.addr.addr[1],
                                                                        event->param.connect.peer_addr.addr.addr[0],
                                                                        event->param.connect.peer_addr.addr_type);

            memcpy((void *)&peer_device, (void *)&event->param.connect.peer_addr, sizeof(struct gap_ble_addr));

            if(!gap_get_bond_status(event->param.connect.conidx))
            {
                /* If it has not been bonded to the peer device, send a bond request */
                printf("not bond with peer device, conidx:%d\r\n", event->param.connect.conidx);
                gap_pairing_req(event->param.connect.conidx);
            }
            else
            {
                /* If it has already been bonded to the peer device, send an encryption request */
                gap_encrypt_req(event->param.connect.conidx);
            }
        }
        break;
#endif

    case GAP_EVT_DISCONNECT:
        {
            printf("gap_callback: GAP_EVT_DISCONNECT, conidx:%d, reason:0x%02X\r\n", event->param.disconnect.conidx,
                                                                                    event->param.disconnect.reason);
            #ifdef WL_ROLE_SLAVE
            gap_adv_start(adv, 0, 0);
            #endif

            #ifdef WL_ROLE_MASTER
            gap_scan_start(&scan_param);
            #endif
        }
        break;
    
    case GATT_EVT_MTU:
		printf("gap_callback: conidx: %d, GATT_EVT_MTU: %d\r\n", event->param.mtu_ind.conidx, event->param.mtu_ind.mtu);
        break;

    case GAP_EVT_LINK_PARAM_REQ:
        {
            struct gap_link_param_update_rsp rsp;
            rsp.accept = true;
            rsp.conidx = event->param.link_param_update_req.conidx;
            rsp.ce_len_max = 2;
            rsp.ce_len_min = 2;
            gap_param_update_rsp(&rsp);
        }
        break;

    case GAP_EVT_LINK_PARAM_UPDATE:
        {
            printf("conn param update,conidx:%d, con_int:%d, latency:%d, timeout%d\r\n", event->param.link_param_update.conidx, 
                                                                                            event->param.link_param_update.con_interval,
                                                                                            event->param.link_param_update.con_latency,
                                                                                            event->param.link_param_update.sup_to);
        }
        break;

    case GAP_EVT_SMP_TK_REQ:
        {
            printf("gap_callback: GAP_EVT_SMP_TK_REQ, type:%d\r\n", event->param.tk_req.tk_type);
            if(event->param.tk_req.tk_type == GAP_TK_TYPE_DISPLAY)
                gap_security_tk_rsp(event->param.nc_req.conidx, local_pin_code, true);
        }
        break;

    case GAP_EVT_SMP_NC_REQ:
        {
            printf("gap_callback: GAP_EVT_SMP_NC_REQ-%d\r\n", event->param.nc_req.number);
            gap_security_nc_rsp(event->param.nc_req.conidx, true);
        }
        break;
	
    case GAP_EVT_SMP_BOND_SUCCESS:
        {
            printf("gap_callback: conidx: %d, GAP_EVT_SMP_BOND_SUCCESS\r\n", event->param.bond.conidx);
            printf("id addr:0x%02X%02X%02X%02X%02X%02X, addr_type:%d\r\n", event->param.bond.peer_id_addr.addr.addr[5],
                                                        event->param.bond.peer_id_addr.addr.addr[4],
                                                        event->param.bond.peer_id_addr.addr.addr[3],
                                                        event->param.bond.peer_id_addr.addr.addr[2],
                                                        event->param.bond.peer_id_addr.addr.addr[1],
                                                        event->param.bond.peer_id_addr.addr.addr[0],
                                                        event->param.bond.peer_id_addr.addr_type);
            if(    (peer_device.addr_type == 0x01)
                && ((peer_device.addr.addr[5] & 0xC0) != 0xC0))
            {
                /* 
                 * If the peer device address is a random resolvable type address,
                 * the whitelist will only take effect when the peer device is added to RAL. 
                */
                gap_add_device_to_resolve_list(&event->param.bond.peer_id_addr, event->param.bond.peer_irk, 1);
                gap_add_device_to_white_list(&event->param.bond.peer_id_addr, 1);
            }
            else
            {
                /*
                 * If the peer device address is a static(public / Private Static) type address,
                 * just add it to the whitelist.
                 */
                gap_add_device_to_white_list(&event->param.bond.peer_id_addr, 1);
            }
        }
        break;

    case GAP_EVT_SMP_BOND_FAILED:
        printf("gap_callback: conidx: %d, GAP_EVT_SMP_BOND_FAILED, status:0x%02X\r\n", event->param.bond.conidx, event->param.bond.status);
        break;

    case GAP_EVT_SMP_ENCRYPT_SUCCESS:
        printf("gap_callback: conidx: %d, GAP_EVT_SMP_ENCRYPT_SUCCESS\r\n", event->param.encrypt.conidx);
        break;
    
    case GAP_EVT_SMP_ENCRYPT_FAILED:
        printf("gap_callback: conidx: %d, GAP_EVT_SMP_ENCRYPT_FAILED, status:0x%02X\r\n", event->param.encrypt.conidx, event->param.encrypt.status);
        break;
    
    case GAP_EVT_ADD_DEVICE_TO_WL:
        {
            printf("gap_callback: GAP_EVT_ADD_DEVICE_TO_WL:0x%02X\r\n", event->param.add_device_to_wl_status);
            if(event->param.add_device_to_wl_status == 0x00)
            {
                /*  */
                #ifdef WL_ROLE_SLAVE
                /* At this point, the peer device can disconnect the currently connected device and rescan and connect again */
                adv_param.filt_policy = GAP_ADV_FILTER_SCAN_WLST_CON_WLST;
                gap_adv_set_param(adv, &adv_param);
                gap_adv_set_adv_data(adv, adv_data, sizeof(adv_data));
                gap_adv_set_scan_rsp(adv, adv_scan_rsp_data, sizeof(adv_scan_rsp_data));
                gap_adv_start(adv, 0, 0);
                #endif

                #ifdef WL_ROLE_MASTER
                /* At this point, the peer device can disconnect the currently connected device and advertising again */
                scan_param.scan_type = GAP_SCAN_TYPE_SEL_OBSERVER; //Only receive advertising data from whitelist devices
                gap_scan_start(&scan_param);
                #endif
            }

        }
        break;

    case GAP_EVT_RMV_DEVICE_FROM_WL:
        printf("gap_callback: GAP_EVT_RMV_DEVICE_TO_WL:0x%02X\r\n", event->param.rmv_device_from_wl_status);
        break;

    case GAP_EVT_ADD_DEVICE_TO_RAL:
        printf("gap_callback: GAP_EVT_ADD_DEVICE_TO_RAL:0x%02X\r\n", event->param.add_device_to_ral_status);
        break;

    default:
        break;
    }
    return 0;
}

static uint16_t gatt_callback(struct gatt_msg *p_msg)
{
    uint8_t uuid_temp[16];
    uint16_t uuid_2 = 0;

    switch(p_msg->msg_evt) {
    case GATTC_MSG_CMP_EVT:
        {
            switch(p_msg->param.gatt_op_cmp.operation) {
            case GATT_OP_NOTIFY:
                printf("notify cmp, conidx:%d, status:0x%02X\r\n", p_msg->conn_idx, p_msg->param.gatt_op_cmp.status);
                break;

            default:
                break;
            }
        }
        break;

    #ifdef WL_ROLE_SLAVE
    case GATTS_MSG_READ_REQ:
        {
            printf("GATTS_MSG_READ_REQ, conidx:%d, att idx:%d\r\n", p_msg->conn_idx, p_msg->att_idx);

            if(p_msg->att_idx == SP_IDX_CHAR1_VALUE)
            {
                uint8_t read_rsp_data[] = {0x00, 0x01, 0x02, 0x03, 0x04};
                memcpy(p_msg->param.gatt_data.p_msg_data, read_rsp_data, sizeof(read_rsp_data));

                return (sizeof(read_rsp_data));
            }
        }
        break;

    case GATTS_MSG_WRITE_REQ:
        {
            printf("GATTS_MSG_WRITE_REQ, conidx:%d, att idx:%d\r\n", p_msg->conn_idx, p_msg->att_idx);

            if(p_msg->att_idx == SP_IDX_CHAR1_VALUE)
            {
                printf("recv data: 0x");
                for(uint8_t i=0; i<p_msg->param.gatt_data.msg_len; i++)
                    printf("%02X", p_msg->param.gatt_data.p_msg_data[i]);
                printf("\r\n");
            }
            else if(p_msg->att_idx == SP_IDX_CHAR1_CFG)
            {
                uint8_t data[2];
                memcpy(data, p_msg->param.gatt_data.p_msg_data, 2);
                if(data[0] & 0x01)
                {
                    printf("ntf enable, att_idx:%d\r\n", p_msg->att_idx);
                    uint8_t send_data[5] = {0x01, 0x02, 0x03, 0x04, 0x05};
                    struct gatt_send_event ntf;
                    ntf.conidx  = p_msg->conn_idx;
                    ntf.att_idx = SP_IDX_CHAR1_VALUE;
                    ntf.p_data  = send_data;
                    ntf.data_len = sizeof(send_data);
                    ntf.svc_id = service_id;
                    gatt_notification(&ntf);
                }
            }
        }
        break;
    #endif

    case GATTC_MSG_LINK_CREATE:
        printf("gatt linkk create, conidx:%d\r\n", p_msg->conn_idx);
        break;
    
    case GATTC_MSG_LINK_LOST:
        printf("gatt linkk lost, conidx:%d\r\n", p_msg->conn_idx);
        break;

    default:
        break;
    }

    return 0;
}

#ifdef WL_ROLE_SLAVE
void app_ble_add_service(void)
{
    struct gatt_service service;

    service.att_nb = SP_IDX_NB;
    service.p_att_tb = simple_profile_att_table;
    service.gatt_msg_handler = gatt_callback;

    service_id = gatt_add_service(&service);
}

void app_ble_start_advertising(void)
{
    /* creat a handle of advertising*/
    adv = gap_adv_create();

    /* set advertising param */
    gap_adv_set_param(adv, &adv_param);
    /* set advertising data */
    gap_adv_set_adv_data(adv, adv_data, sizeof(adv_data));
    /* set advertising scan response data */
    gap_adv_set_scan_rsp(adv, adv_scan_rsp_data, sizeof(adv_scan_rsp_data));
    /* start sadvertising */
    gap_adv_start(adv, 0, 0);
}
#endif

void app_ble_init(void)
{
    printf("app_ble_init\r\n");
    
    /* set GAP event callback*/
    gap_set_cb_func(gap_callback);

    /* set security param */
    struct gap_security_param smp_param;
    smp_param.mitm = true;
    smp_param.secure_connection = false;
    smp_param.bond = true;
    smp_param.rsp_mode = ENABLE_AUTO_RSP;
    smp_param.oob_used = GAP_OOB_AUTH_DATA_NOT_PRESENT;
    smp_param.io_cap = GAP_IO_CAP_NO_INPUT_NO_OUTPUT;
    gap_security_param_init(&smp_param);

    /* delete all bond info */
    gap_deletet_all_bond_info();
    /* delete all device from white list */
    gap_remove_device_from_white_list(NULL, 0);

    #ifdef WL_ROLE_MASTER
    gap_scan_start(&scan_param);
    #endif 

    #ifdef WL_ROLE_SLAVE
    /* add service profile, The GAP callback event is GATT_EVT_PROFILE_ADDED*/
    app_ble_add_service();
    #endif
}


