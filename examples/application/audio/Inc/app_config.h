#ifndef _APP_CONFIG_H
#define _APP_CONFIG_H

// <<< Use Configuration Wizard in Context Menu >>>

/* ========================================================== */
/* =========          DSP configuration             ========= */
/* ========================================================== */

// <h> DSP Configuration

#define DSP_CODE_LOAD_FROM_SDCARD           1
#define DSP_CODE_LOAD_FROM_MCU_FLASH        2
#define DSP_CODE_LOAD_FROM_DSP_FLASH        3
// <o> DSP_CODE_LOAD_MODE
//  <i> choose dsp code load mode: 
//  <i>     DSP_CODE_LOAD_FROM_SDCARD: dsp bin is stored in sd card; 
//  <i>     DSP_CODE_LOAD_FROM_MCU_FLASH: dsp bin is compiled into MCU XIP bin file;
//  <i>     DSP_CODE_LOAD_FROM_DSP_FLASH: DSP code running in DSP XIP Flash.
//  <1=> DSP_CODE_LOAD_FROM_SDCARD
//  <2=> DSP_CODE_LOAD_FROM_MCU_FLASH
//  <3=> DSP_CODE_LOAD_FROM_DSP_FLASH
#define DSP_CODE_LOAD_MODE                  2

// </h>

/* ========================================================== */
/* =========         FreeRTOS configuration         ========= */
/* ========================================================== */

// <h> FreeRTOS Configuration

// <o> ENABLE_RTOS_MONITOR
//  <i> check to enable or disable RTOS monitor, default: DISABLE
//  <0=> DISABLE
//  <1=> ENABLE
#define ENABLE_RTOS_MONITOR                 1

// <o> FREERTOS_MAX_PRIORITY
//  <i> used to define priority of monitor task
//  <1-10:1>
#define FREERTOS_MAX_PRIORITY               10

// <o> MONITOR_TASK_PRIORITY
//  <i> used to define priority of monitor task, should not be larger than FREERTOS_MAX_PRIORITY
#define MONITOR_TASK_PRIORITY               1
#if MONITOR_TASK_PRIORITY > FREERTOS_MAX_PRIORITY
    #error "MONITOR_TASK_PRIORITY should not be larger than FREERTOS_MAX_PRIORITY"
#endif

// <o> APP_TASK_PRIORITY
//  <i> used to define priority of app task, should not be larger than FREERTOS_MAX_PRIORITY
#define APP_TASK_PRIORITY                   3
#if APP_TASK_PRIORITY > FREERTOS_MAX_PRIORITY
    #error "APP_TASK_PRIORITY should not be larger than FREERTOS_MAX_PRIORITY"
#endif

// <o> RPMSG_TASK_PRIORITY
//  <i> used to define priority of rpmsg task, should not be larger than FREERTOS_MAX_PRIORITY
#define RPMSG_TASK_PRIORITY                 6
#if RPMSG_TASK_PRIORITY > FREERTOS_MAX_PRIORITY
    #error "RPMSG_TASK_PRIORITY should not be larger than FREERTOS_MAX_PRIORITY"
#endif

// <o> AUDIO_SCENE_TASK_PRIORITY
//  <i> used to define priority of rpmsg task, should not be larger than FREERTOS_MAX_PRIORITY
#define AUDIO_SCENE_TASK_PRIORITY           6
#if AUDIO_SCENE_TASK_PRIORITY > FREERTOS_MAX_PRIORITY
    #error "AUDIO_SCENE_TASK_PRIORITY should not be larger than FREERTOS_MAX_PRIORITY"
#endif

// <o> MONITOR_TASK_STACK_SIZE
//  <i> used to define priority of monitor task
#define MONITOR_TASK_STACK_SIZE             128

// <o> APP_TASK_STACK_SIZE
//  <i> used to define priority of APP task
#define APP_TASK_STACK_SIZE                 1024 //256

// <o> RPMSG_TASK_STACK_SIZE
//  <i> used to define priority of RPMSG task
#define RPMSG_TASK_STACK_SIZE                2048

// <o> AUDIO_SCENE_TASK_STACK_SIZE
//  <i> used to define priority of audio scene task
#define AUDIO_SCENE_TASK_STACK_SIZE          1024

// </h>
// <<< end of configuration section >>>

#endif  // _APP_CONFIG_H
