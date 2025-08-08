#include <assert.h>
#include "app_config.h"
#include "app_audio.h"
#include "audio_scene.h"
#include "co_list.h"

#include "mp3_sample.h"
#include "sbc_sample.h"

#define APP_AUDIO_DATA_READY_THD            6
#define APP_AUDIO_DATA_BUFFER_MAX           12

enum app_audio_mode_t {
    APP_AUDIO_MODE_IDLE,
    APP_AUDIO_MODE_A2DP_SINK,
    APP_AUDIO_MODE_A2DP_SOURCE,
    APP_AUDIO_MODE_SCO,
    APP_AUDIO_MODE_TONE,
    APP_AUDIO_MODE_VOICE_RECOGNIZE,
};

static enum app_audio_mode_t audio_mode =  APP_AUDIO_MODE_IDLE;
static uint32_t audio_data_counter = 0;
static audio_scene_t *audio_scene;

static uint32_t tone_offset = 0;
static uint32_t tone_single_size = 128;
static uint8_t *tone_data;
static uint32_t tone_size;

static uint32_t mp3_rd_offset = 0;
#define A2DP_SOURCE_MP3_RAW_DATA_LENGTH         512     //the length transmit to decoder each time

static void audio_pa_disable(void)
{

}

static void audio_pa_enable(void)
{

}

static uint32_t request_raw_tone_cb(uint8_t *data, uint32_t length)
{
    if (tone_offset >= tone_size) {
        return 0;
    }

    if((tone_offset + length) <= tone_size){
        memcpy(data, &tone_data[tone_offset], length);
        tone_offset += length;
    }
    else{
        length = tone_size - tone_offset;
        memcpy(data, &tone_data[tone_offset], length);
        tone_offset += length;
    }
    
    if (tone_offset >= tone_size) {
        app_audio_tone_stop();
    }
    
    return length;
}

static uint32_t request_raw_mp3_cb(uint8_t *data, uint32_t length)
{
    uint32_t total_length = mp3_sample_get_size();
    
    if((mp3_rd_offset + length) <= total_length){
        memcpy(data, &mp3_sample[mp3_rd_offset], length);
        mp3_rd_offset += length;
    }
    else{
        length = total_length - mp3_rd_offset;
        memcpy(data, &mp3_sample[mp3_rd_offset], length);
        mp3_rd_offset = 0;    
    }
    
    return length;
}

static void app_audio_stop(void)
{
    switch(audio_mode) {
        case APP_AUDIO_MODE_A2DP_SINK:
            app_audio_a2dp_sink_stop();
            break;
        case APP_AUDIO_MODE_SCO:
            app_audio_sco_stop();
            break;
        case APP_AUDIO_MODE_A2DP_SOURCE:
            app_audio_a2dp_source_stop();
            break;
        case APP_AUDIO_MODE_TONE:
            app_audio_tone_stop();
            break;
        default:
            break;
    }
}

void app_audio_a2dp_sink_start(audio_type_t audio_type, uint32_t sample_rate)
{
    audio_a2dp_sink_param_t param;

    if ((audio_mode == APP_AUDIO_MODE_A2DP_SINK) || (audio_mode == APP_AUDIO_MODE_A2DP_SOURCE)) {
        return;
    }
    
    if (audio_mode != APP_AUDIO_MODE_IDLE) {
        app_audio_stop();
    }

    param.sample_rate = sample_rate;
    param.channels = AUDIO_CHANNELS_STEREO;
    param.decoder_type = audio_type;
    param.hw_type = AUDIO_HW_TYPE_CODEC;
    param.hw_base_addr = I2S0_BASE;
    
    if (audio_type == AUDIO_TYPE_SBC) {
    }
    else if (audio_type == AUDIO_TYPE_AAC) {
        param.decoder_param.aac.PcmWidth = 16;
    }
    else {
        assert(0);
    }

    assert(audio_mode == APP_AUDIO_MODE_IDLE);

    audio_scene = audio_scene_create(&audio_a2dp_sink_operator, &param);
    assert(audio_scene != NULL);
    audio_mode = APP_AUDIO_MODE_A2DP_SINK;
}

void app_audio_a2dp_sink_stop(void)
{
    if (audio_mode == APP_AUDIO_MODE_A2DP_SINK) {        
        audio_scene_destroy(audio_scene);
        audio_mode = APP_AUDIO_MODE_IDLE;
        audio_pa_disable();
    }
}

void app_audio_a2dp_sink_play(uint8_t *buffer, uint32_t length)
{
    if (audio_mode == APP_AUDIO_MODE_A2DP_SINK) {
        if (audio_scene_decoder_started(audio_scene)) {
            audio_pa_enable();
        }
        audio_scene_recv_encoded_data(audio_scene, true, buffer, length);
    }
}

void app_audio_sco_start(audio_type_t audio_type, audio_sco_report_encoded_frame report_enc_cb, void *report_enc_arg)
{
    audio_sco_param_t param;
    
    if (audio_mode == APP_AUDIO_MODE_SCO) {
        return;
    }
    
    if (audio_mode != APP_AUDIO_MODE_IDLE) {
        app_audio_stop();
    }

    if (audio_type == AUDIO_TYPE_MSBC) {
        printf("SCO: msbc.\r\n");
        param.sample_rate = 16000;
        
        param.encoder_param.msbc.i_bitrate = 128000;
        param.encoder_param.msbc.i_samp_freq = 16000;
    }
    else {
        printf("SCO: cvsd.\r\n");
        param.sample_rate = 8000;
        
        param.decoder_param.pcm.sample_rate = 8000;
        param.decoder_param.pcm.frame_size = 120; //60
        param.decoder_param.pcm.channels = 1;
    }
    param.audio_type = audio_type;
    param.hw_type = AUDIO_HW_TYPE_CODEC;
    param.hw_base_addr = I2S0_BASE;
    param.report_enc_cb = report_enc_cb;
    param.report_enc_arg = report_enc_arg;

    assert(audio_mode == APP_AUDIO_MODE_IDLE);

    audio_scene = audio_scene_create(&audio_sco_operator, &param);
    audio_mode = APP_AUDIO_MODE_SCO;
    assert(audio_scene != NULL);
}

void app_audio_sco_stop(void)
{
    if (audio_mode == APP_AUDIO_MODE_SCO) {        
        audio_scene_destroy(audio_scene);
        audio_mode = APP_AUDIO_MODE_IDLE;
        audio_pa_disable();
    }
}

void app_audio_sco_recv(bool valid, uint8_t audio_type, uint8_t *buffer, uint32_t length)
{
    if (audio_mode == APP_AUDIO_MODE_SCO) {
        if (audio_scene_decoder_started(audio_scene)) {
            audio_pa_enable();
        }
        if (audio_type == AUDIO_TYPE_MSBC) {
            audio_scene_recv_encoded_data(audio_scene, valid, buffer+2, length-3);
        }
        else {
            audio_scene_recv_encoded_data(audio_scene, valid, buffer, length);
        }
    }
}

void app_audio_a2dp_source_start(audio_type_t audio_type, struct sbc_encoder_param *sbc_param, audio_a2dp_source_report_encoded_frame report_enc_cb, void *report_enc_arg)
{
    audio_a2dp_source_param_t param;

    if (audio_mode == APP_AUDIO_MODE_A2DP_SOURCE) {
        return;
    }
    
    if (audio_mode != APP_AUDIO_MODE_IDLE) {
        app_audio_stop();
    }

    param.channels = 2;
    param.sample_rate = sbc_param->i_samp_freq;
    
    param.hw_type = AUDIO_HW_TYPE_I2S;
    param.hw_base_addr = I2S0_BASE;
    param.report_enc_cb = report_enc_cb;
    param.report_enc_arg = report_enc_arg;
    
    param.audio_input_type = audio_type;
    param.dec_req_raw_cb = request_raw_mp3_cb;
        
    param.audio_output_type = AUDIO_TYPE_SBC;
    param.encoder_param.sbc.i_samp_freq = param.sample_rate;
    param.encoder_param.sbc.i_num_chan = param.channels;
    param.encoder_param.sbc.i_subbands = sbc_param->i_subbands;//8;
    param.encoder_param.sbc.i_blocks = sbc_param->i_blocks;//16;
    param.encoder_param.sbc.i_bitpool = sbc_param->i_bitpool;
    param.encoder_param.sbc.i_snr = sbc_param->i_snr;
    
    assert(audio_mode == APP_AUDIO_MODE_IDLE);

    audio_scene = audio_scene_create(&audio_a2dp_source_operator, &param);
    assert(audio_scene != NULL);
    audio_mode = APP_AUDIO_MODE_A2DP_SOURCE;
}

void app_audio_a2dp_source_stop(void)
{
    if (audio_mode == APP_AUDIO_MODE_A2DP_SOURCE) {        
        audio_scene_destroy(audio_scene);
        audio_mode = APP_AUDIO_MODE_IDLE;
    }
}

void app_audio_tone_play(audio_type_t audio_type, uint8_t *tone_sample, uint32_t tone_len)
{
    audio_tone_param_t param;
    
    if (audio_mode == APP_AUDIO_MODE_TONE) {
        return;
    }
    
    tone_offset = 0;
    if(tone_sample == NULL){
        tone_data = sbc_sample;
        tone_size = sbc_sample_get_size();
    }
    else{
        tone_data = tone_sample;
        tone_size = tone_len;
    }
    
    param.audio_type = audio_type;
    if ((audio_type != AUDIO_TYPE_SBC)
            && (audio_type != AUDIO_TYPE_SBC_V2)
            && (audio_type != AUDIO_TYPE_MP3)) {
        assert(0);
    }
    
    param.hw_type = AUDIO_HW_TYPE_CODEC;
    param.hw_base_addr = I2S0_BASE;
    param.channels = 2;
    param.sample_rate = 16000;
    param.req_raw_cb = request_raw_tone_cb;
    
    if (audio_mode == APP_AUDIO_MODE_IDLE) {
        audio_scene = audio_scene_tone_play(&param);
        audio_mode = APP_AUDIO_MODE_TONE;
        assert(audio_scene != NULL);
    }
    else{
        audio_scene_tone_play(&param);
    }
}

void app_audio_tone_stop(void)
{
    if (audio_mode != APP_AUDIO_MODE_IDLE) {
        audio_scene_tone_stop();
        if (audio_mode == APP_AUDIO_MODE_TONE) {
            audio_mode = APP_AUDIO_MODE_IDLE;
        }
    }
}
