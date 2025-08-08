#ifndef _APP_AUDIO_H
#define _APP_AUDIO_H

#include <stdint.h>
#include <stdbool.h>

typedef enum {
    AUDIO_TYPE_PCM,
    AUDIO_TYPE_SBC,
    AUDIO_TYPE_MP3,
    AUDIO_TYPE_AAC,
    AUDIO_TYPE_CVSD,
    AUDIO_TYPE_MSBC,
    AUDIO_TYPE_LC3,
    AUDIO_TYPE_SBC_V2,
    AUDIO_TYPE_OPUS_V2,
} audio_type_t;

struct sbc_encoder_param {
    uint32_t i_samp_freq;
    uint32_t i_num_chan;
    uint32_t i_subbands;
    uint32_t i_blocks;
    uint32_t i_bitpool;
    uint32_t i_snr;
};

typedef void (*audio_sco_report_encoded_frame)(void *arg, uint8_t *data, uint16_t length);
typedef void (*audio_a2dp_source_report_encoded_frame)(void *arg, uint8_t *data, uint16_t length);

void app_audio_a2dp_sink_start(audio_type_t audio_type, uint32_t sample_rate);
void app_audio_a2dp_sink_stop(void);
void app_audio_a2dp_sink_play(uint8_t *buffer, uint32_t length);

void app_audio_sco_start(audio_type_t audio_type, audio_sco_report_encoded_frame report_enc_cb, void *report_enc_arg);
void app_audio_sco_stop(void);
void app_audio_sco_recv(bool valid, uint8_t audio_type, uint8_t *buffer, uint32_t length);

void app_audio_a2dp_source_start(audio_type_t audio_type, struct sbc_encoder_param *sbc_param, audio_a2dp_source_report_encoded_frame report_enc_cb, void *report_enc_arg);
void app_audio_a2dp_source_stop(void);

void app_audio_tone_play(audio_type_t audio_type, uint8_t *tone_sample, uint32_t tone_len);
void app_audio_tone_stop(void);

#endif  // _APP_AUDIO_H
