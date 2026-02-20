/**
 * @file application.h
 *
 * @brief 
 *   Application Header file
 *
 * @Company 
 *    Microchip Technology Inc.
 *
 * @Summary
 *   Header file defining application-specific details.
 *
 * @Description
 *   This header file provides definitions and structures specific to the application,
 *   including configuration settings, function prototypes, and any other necessary details.
 */

// DOM-IGNORE-BEGIN
/*******************************************************************************
* Copyright (C) 2021 Microchip Technology Inc. and its subsidiaries.
*
* Subject to your compliance with these terms, you may use Microchip software
* and any derivatives exclusively with Microchip products. It is your
* responsibility to comply with third party license terms applicable to your
* use of third party software (including open source software) that may
* accompany Microchip software.
*
* THIS SOFTWARE IS SUPPLIED BY MICROCHIP "AS IS". NO WARRANTIES, WHETHER
* EXPRESS, IMPLIED OR STATUTORY, APPLY TO THIS SOFTWARE, INCLUDING ANY IMPLIED
* WARRANTIES OF NON-INFRINGEMENT, MERCHANTABILITY, AND FITNESS FOR A
* PARTICULAR PURPOSE.
*
* IN NO EVENT WILL MICROCHIP BE LIABLE FOR ANY INDIRECT, SPECIAL, PUNITIVE,
* INCIDENTAL OR CONSEQUENTIAL LOSS, DAMAGE, COST OR EXPENSE OF ANY KIND
* WHATSOEVER RELATED TO THE SOFTWARE, HOWEVER CAUSED, EVEN IF MICROCHIP HAS
* BEEN ADVISED OF THE POSSIBILITY OR THE DAMAGES ARE FORESEEABLE. TO THE
* FULLEST EXTENT ALLOWED BY LAW, MICROCHIP'S TOTAL LIABILITY ON ALL CLAIMS IN
* ANY WAY RELATED TO THIS SOFTWARE WILL NOT EXCEED THE AMOUNT OF FEES, IF ANY,
* THAT YOU HAVE PAID DIRECTLY TO MICROCHIP FOR THIS SOFTWARE.
*******************************************************************************/
// DOM-IGNORE-END

#ifndef CPAP_APPC_H    // Guards against multiple inclusion
#define CPAP_APPC_H

/*******************************************************************************
 Header files inclusions
 *******************************************************************************/
#include <stddef.h>                     // Defines NULL
#include <stdbool.h>                    // Defines true
#include "definitions.h"
#include "mc_types.h"


/*******************************************************************************
 Private data-types
 *******************************************************************************/
#define SFM_FLOW_SENSOR_SLAVE_ADDR                    0x01U
#define SFM_GET_SWV_CMD                               0x01U
#define SFM_GET_RST_CMD                               0x0DU
#define SFM_GET_START_CMD                             0x0EU
#define SFM_GET_PRESS_LIM_CMD                         0x06U
#define SFM_GET_PRESS_CMD                             0x07U
#define SFM_GET_PRESS_FLOW_CMD                        0x09U
#define SFM_GET_FLOW_CMD                              0x10U
#define SFM_GET_TEMP_FORCE_CMD                        0x1BU




typedef enum
{
    SFM_STATE_GET_RST_CMD,
    SFM_STATE_READ_RST,
    SFM_STATE_GET_START_CMD,
    SFM_STATE_READ_START,
    SFM_STATE_GET_SWV_CMD,
    SFM_STATE_READ_SWV,
    SFM_STATE_GET_PRESSURE_LIMITS_CMD,
    SFM_STATE_READ_PRESSURE_LIMITS,
    SFM_STATE_GET_PRESSURE_CMD,
    SFM_STATE_READ_PRESSURE,
    SFM_STATE_GET_PRES_FLOW_CMD, 
    SFM_STATE_READ_PRES_FLOW,        
    SFM_STATE_GET_FLOW_CMD, 
    SFM_STATE_READ_FLOW,
    SFM_STATE_GET_TEMP_OFST_CMD, 
    SFM_STATE_READ_TEMP_OFST,
    SFM_STATE_GET_TEMP_SCAL_CMD, 
    SFM_STATE_READ_TEMP_SCAL,
    SFM_STATE_GET_TEMP_CMD, 
    SFM_STATE_READ_TEMP,   
    SFM_STATE_WAIT_RST_COMPLETE,        
    SFM_STATE_WRITE,
    SFM_STATE_WAIT_WRITE_COMPLETE,
    SFM_STATE_CHECK_INTERNAL_WRITE_STATUS,
    SFM_STATE_READ,
    SFM_STATE_WAIT_READ_COMPLETE,
    SFM_STATE_VERIFY,
    SFM_STATE_IDLE,
    SFM_STATE_XFER_SUCCESSFUL,
    SFM_STATE_XFER_ERROR

} SFM_STATES;

typedef enum
{
    CPAP_TRANSFER_STATUS_IN_PROGRESS,
    CPAP_TRANSFER_STATUS_SUCCESS,
    CPAP_TRANSFER_STATUS_ERROR,
    CPAP_TRANSFER_STATUS_IDLE,

} CPAP_TRANSFER_STATUS;

typedef enum
{
    CPAP_RECEIVE_STATUS_IN_PROGRESS,
    CPAP_RECEIVE_STATUS_SUCCESS,
    CPAP_RECEIVE_STATUS_ERROR,
    CPAP_RECEIVE_STATUS_IDLE,

} CPAP_RECEIVE_STATUS;


typedef enum
{
    NORMAL_OPERATION = 0U,
    MPU_COMM_ERROR = (1U << 1U),
    SFM_COMM_ERROR = (1U << 2U),
    MC_INTERNAL_FALUT = (1U << 3U), 
    AIR_LEAK_DETECT = (1U << 4U),
            
} CPAP_OPERATION_STATUS;


 typedef enum{
    Cpap_Disable, /* cpap application disable */
    Cpap_Enable,  /* cpap application disable */
}cpapApp_state;

typedef enum{
    CPAP_OPENLOOP_CONTROL,
    CPAP_VOLUME_CONTROL,
    CPAP_PRESSURE_CONTROL,      
}cpapApp_mode;

typedef struct
{
    int16_t min_sfmpressure;      /* SFM sensor minimum pressure */
    int16_t max_sfmpressure;      /* SFM sensor minimum pressure */
    int16_t digout_min_pressure;  /* SFM sensor intermediate pressure factor low value */ 
    int16_t digout_max_pressure;  /* SFM sensor intermediate pressure factor max value */
    float32_t sensitivity_p;      /* sensitivity of the pressure */
    int16_t meas_pressure_raw;    /* measured pressure value */
    int32_t meas_flow_raw;        /* measured pressure value */
    int16_t meas_temp_raw;        /* measured pressure value */
    
}cpapSFM_Input_s;

typedef struct
{
    float32_t meas_pressure;    /* measured pressure value */
    float32_t meas_flow;        /* measured pressure value */
    float32_t meas_temp;        /* measured pressure value */
    float32_t volume;
    CPAP_OPERATION_STATUS status;
}cpapSFM_Output_s;

typedef struct
{
    cpapApp_mode control_mode;
    bool data_update_flag;
    uint8_t start_stop_input;      /* Start-Stop Input */
    uint16_t volume;               /* Input Volume*/
    uint16_t pressure_low;  /* SFM sensor intermediate pressure factor low value */ 
    uint16_t pressure_high;  /* SFM sensor intermediate pressure factor max value */
    uint8_t low_pressure_set_time;      /* sensitivity of the pressure */
    uint8_t high_pressure_set_time;      /* sensitivity of the pressure*/
    uint16_t open_speed_ref_l;
    uint16_t open_speed_ref_h;
    uint8_t ramp_rate;
    
}cpapMPU_Input_s;


typedef struct
{
    CPAP_OPERATION_STATUS   status;
    uint8_t cpap_status;
    int16_t motor_speed;      /* Start-Stop Input */
    int16_t flow_rate;               /* Input Volume*/
    int16_t pressure;  /* SFM sensor intermediate pressure factor low value */ 
    int16_t volume;  /* SFM sensor intermediate pressure factor max value */
    uint16_t temperature;      /* sensitivity of the pressure */
    uint8_t respiratory_rate;      /* sensitivity of the pressure */
    
}cpapMPU_Output_s;



/*******************************************************************************
 * Interface variables
 *******************************************************************************/


extern cpapSFM_Input_s cpapSFM_Input_gds;
extern cpapSFM_Output_s cpapSFM_Output_gds;
extern cpapMPU_Input_s cpapMPU_Input_gds;
extern cpapMPU_Output_s cpapMPU_Output_gds;
extern bool leak_detection;
/*******************************************************************************
 Interface Functions
 *******************************************************************************/

void cpap_SFM_Init(void);
/**
 * @brief CPAP Application initialization
 *
 * @details Initializes the CPAP application.
 *
 * @param[in] None
 * @param[in/out] None
 * @param[out] None
 *
 * @return None
 */

void cpap_SFM_Disable(void);

/**
 * @brief CPAP Application Disable
 *
 * @details Disable the CPAP application.
 *
 * @param[in] None
 * @param[in/out] None
 * @param[out] None
 *
 * @return None
 */

void cpap_MPU_CommmInit(void);

/**
 * @brief Application 
 *
 * @details Executes the CPAP application.
 *
 * @param[in] None
 * @param[in/out] None
 * @param[out] None
 *
 * @return None
 */

void cpap_CommunicationInit(void);
/*******************************************************************************
 Interface Functions
 *******************************************************************************/
/**
 * @brief CPAP Application initialization
 *
 * @details Initializes the CPAP application.
 *
 * @param[in] None
 * @param[in/out] None
 * @param[out] None
 *
 * @return None
 */

void cpap_CommunicationScheduler(cpapApp_state cpap_status);
/**
 * @brief CPAP Application Disable
 *
 * @details Disable the CPAP application.
 *
 * @param[in] None
 * @param[in/out] None
 * @param[out] None
 *
 * @return None
 */

/**
 * @brief CPAP application UART communication ISR
 *
 * @details Interrupt service routine for cpap application communication.
 *
 * @param[out] None
 *
 * @return None
 */

void SFM_Callback_Tx(DMAC_TRANSFER_EVENT status, uintptr_t context);

void SFM_Callback_Rx(DMAC_TRANSFER_EVENT status, uintptr_t context);

void MPU_Callback_Tx(DMAC_TRANSFER_EVENT status, uintptr_t context);

void MPU_Callback_Rx(DMAC_TRANSFER_EVENT status, uintptr_t context);

#endif //CPAP_APP_H

/**
 End of File
*/
