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

#define SP_CHAR1_UUID            0xFFF3
#define SP_CHAR2_UUID            {0xba, 0x5c, 0xFF, 0xF4, 0x04, 0xa3, 0x40, 0x71, 0xa0, 0xb5, 0x35, 0x85, 0x3e, 0xb0, 0x83, 0x07}

/*
 * UUID table that the client pays attention to. 
 * If the server contains the characteristics of these UUIDs, 
 * the client can communicate with the server using the indexes in the table below
*/
const gatt_uuid_t client_att_tb[] =
{
    [0]  =
    { UUID_SIZE_2, UUID16_ARR(SP_CHAR1_UUID)},
    [1]  =
    { UUID_SIZE_16, SP_CHAR2_UUID},
};

uint8_t client_id;

static gap_scan_param_t scan_param = {
    .scan_type = GAP_SCAN_TYPE_GEN_DISC,
    .own_addr_type = GAP_ADDR_TYPE_STATIC,
    .scan_intv = 40,
    .scan_window = 30,
    .phy_mode = GAPM_PHY_TYPE_LE_1M,
    .duration = 0,
    .dup_filt_pol = 0,
};

static uint16_t gap_callback(struct gap_event *event)
{
    switch(event->type) {   
    case GATT_EVT_PROFILE_ADDED:
        {
            printf("gap_callback: GATT_EVT_PROFILE_ADDED: 0x%02X\r\n", event->param.profile_added_status);

            /* client profile has been added successfully, then the scanning can be started */
            gap_scan_start(&scan_param);
        }
        break;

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
            uint8_t *adv_name;
            bool have_name_ad_type = false;
            uint16_t adv_len = 0;
            uint8_t adv_type = 0;
            uint16_t offset = 0;

            /*
             * excute adv name
             * AD structure:  Length | AD_type | Value 
            */

            while(offset < event->param.adv_rpt->length)
            {
                adv_len = event->param.adv_rpt->data[offset];
                adv_type = event->param.adv_rpt->data[offset + 1];
                offset += (adv_len + 1); //Next AD structure
                if(adv_type == GAP_ADVTYPE_LOCAL_NAME_COMPLETE || adv_type == GAP_ADVTYPE_LOCAL_NAME_SHORT)
                {
                    have_name_ad_type = true;
                    offset -= (adv_len + 1); //Current AD structure
                    adv_name = (uint8_t *)(&event->param.adv_rpt->data[offset + 1 + 1]);
                    break;
                }
            }

            if(have_name_ad_type)
            {
                char periphreal_name[] = "30xx_Simple_Periphreal";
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
                    conn_param.phy_mode = GAPM_PHY_TYPE_LE_1M;
                    conn_param.ce_len_max = 2;
                    conn_param.ce_len_min = 2;

                    /* Initiate connection requests to peer devices */
                    gap_conn_start(&conn_param);       
                }
            }
        }
        break;

    case GAP_EVT_MASTER_CONNECT:
        {
            //gap_get_link_version(event->param.connect.conidx);
            //gap_get_link_rssi(event->param.connect.conidx);
            //gap_get_link_features(event->param.connect.conidx);
            printf("master connect[%d], connect num: %d\r\n", event->param.connect.conidx, gap_get_connect_num());
            gatt_mtu_exchange_req(client_id, event->param.connect.conidx, 247);

            /* Discovery all attributes of the peer device , The GATT callback event is GATTC_MSG_SVC_REPORT and GATTC_MSG_CMP_EVT*/
            gatt_discovery_all_peer_svc(client_id, event->param.connect.conidx);
        }
        break;

    case GAP_EVT_DISCONNECT:
        printf("gap_callback: GAP_EVT_DISCONNECT, conidx:%d, reason:0x%02X\r\n", event->param.disconnect.conidx,
                                                                                 event->param.disconnect.reason);
        gap_scan_start(&scan_param);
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

    case GAP_EVT_LINK_RSSI:
        printf("gap_callback: conidx: %d, GAP_EVT_LINK_RSSI: %d\r\n", event->param.gap_link_rssi.conidx, event->param.gap_link_rssi.link_rssi);
        break;

    case GAP_EVT_PHY_IND:
        printf("gap_callback: conidx: %d, GAP_EVT_PHY_IND: %d\r\n", event->param.gap_phy_ind.conidx, event->param.gap_phy_ind.tx_phy);
        break;

    case GAP_EVT_PHY_REJECT:
        printf("gap_callback: conidx: %d, GAP_EVT_PHY_REJECT, status: %d\r\n", event->param.gap_phy_update_reject.conidx, event->param.gap_phy_update_reject.status);
        break;

    case GAP_EVT_LINK_VER:
        printf("gap_callback: conidx: %d, GAP_EVT_LINK_VER\r\n", event->param.gap_link_ver.conidx);
        break;

    case GAP_EVT_LINK_FEATURE:
        printf("gap_callback: conidx: %d, GAP_EVT_LINK_FEATURE:%d\r\n", event->param.gap_link_feature.conidx, event->param.gap_link_feature.features[0]);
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
                
            case GATT_OP_PEER_SVC_DISC_END:
                {
                    /* GATT peer device service discovery is ended  */
                    printf("dicovery peer service end, status:%02X\r\n", p_msg->param.gatt_op_cmp.status);
                }
                break;
            case GATT_OP_PEER_SVC_REGISTERED:
                {
                    /* 
                     * GATT peer device service registered, only reported when client.p_att_tb is not NULL. 
                     * We can use the index of Table client_att_tb[] for GATT operations.
                    */
                    printf("peer char_hdl registered\r\n");
                    gatt_client_enable_event_t event_enable;
                    event_enable.client_id = client_id;
                    event_enable.conidx = p_msg->conn_idx;
                    event_enable.att_idx = 0;  //uuid: 0xFFF3, element index of client_att_tb[];
                    gatt_client_enable_ntf_ind(&event_enable, ENABLE_TYPE_NTF);
                }
                break;

            case GATT_OP_READ:
                printf("read cmp, status:0x%02X\r\n", p_msg->param.gatt_op_cmp.status);
                break;

            case GATT_OP_WRITE_REQ:
                printf("write req cmp, status:0x%02X\r\n", p_msg->param.gatt_op_cmp.status);
                break;

            default:
                break;
            }
        }
        break;
    
    /* result of gatt_discovery_all_peer_svc() or  gatt_discovery_peer_svc */
    case GATTC_MSG_SVC_REPORT:
        {
            gatt_svc_report_t *svc_dis = (gatt_svc_report_t *)(p_msg->param.gatt_data.p_msg_data);

            for(int i=0; i<svc_dis->uuid.size; i++)
                uuid_temp[i] = svc_dis->uuid.p_uuid[svc_dis->uuid.size -1 - i];
            if(svc_dis->uuid.size == 16)
            {
                uuid_2 = uuid_temp[2]*256  + uuid_temp[3];
                printf("service reeport, uuid:0x%04X, s_hdl:0x%04X, e_hdl:0x%04X\r\n", uuid_2, svc_dis->start_hdl, svc_dis->end_hdl);
            }
            else
            {
                uuid_2 =uuid_temp[0]*256  + uuid_temp[1];
                printf("service reeport, uuid:0x%04X, s_hdl:0x%04X, e_hdl:0x%04X\r\n", uuid_2, svc_dis->start_hdl, svc_dis->end_hdl);
            }
        }
        break;
    
    /* result of read opration */
    case GATTC_MSG_READ_IND:
        {
            printf("gatt read ind, conidx:%d\r\n", p_msg->conn_idx);
            printf("read valuee: 0x");
            for(uint16_t i=0; i<p_msg->param.gatt_data.msg_len; i++)
            {
                printf("%02X", p_msg->param.gatt_data.p_msg_data[i]);
            }
                printf("\r\n");
        }
        break;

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

void app_ble_add_client(void)
{
    struct gatt_client client;
    client.p_att_tb = client_att_tb;         //Can be set to NULL, when set to NULL, client.att_nb is 0
    client.att_nb = 2;
    client.gatt_msg_handler = gatt_callback; //set GATT event callback
    client_id = gatt_add_client(&client);
}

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

    /* add client profile, The GAP callback event is GATT_EVT_PROFILE_ADDED*/
    app_ble_add_client();
}


