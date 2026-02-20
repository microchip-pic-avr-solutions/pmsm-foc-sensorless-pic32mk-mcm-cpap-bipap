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

#ifndef CPAP_APP_H    // Guards against multiple inclusion
#define CPAP_APP_H

/*******************************************************************************
 Header files inclusions
 *******************************************************************************/
#include <stddef.h>                     // Defines NULL
#include <stdbool.h>                    // Defines true
#include <stdlib.h>                     // Defines EXIT_FAILURE
#include "definitions.h"
#include "mc_types.h"
#include "cpap_communication.h"


/*******************************************************************************
CPAP Application configuration options
*******************************************************************************/

#define CPAP_INHALE_PRES_DFLT (float32_t)(10.0f) //cmH20
#define CPAP_EXHALE_PRES_DFLT (float32_t)(2.0f) //cmH20
#define CPAP_MIN_PRES (float32_t)(2.0f) //cmH20
#define CPAP_MAX_PRES (float32_t)(20.0f) //cmH20
#define CPAP_INHALE_OPLSPEED_DFLT (float32_t) 4000 // [rpm]
#define CPAP_EXHALE_OPLSPEED_DFLT (float32_t) 15000 // [rpm]
#define CPAP_LEAK_DETECT_TIME  1U // time in sec
#define CPAP_PRESS_LEAK_FACTOR (float32_t) 0.3f // pressure leak detection factor
#define CPAP_RPM_PRESSURE_FACTOR_OPL (float32_t) 0.00086363

#define CPAP_LEAK_TIMER_COUNT   (uint16_t)(1000U*CPAP_LEAK_DETECT_TIME)
#define CPAP_PRSS_SAMPLE_TIME (float32_t)0.004f
#define RAD_TO_RPM_FACTOR (float32_t) (30.0f/3.14f)
/*******************************************************************************
 Private data-types
 *******************************************************************************/





typedef struct
 {
    bool foc_enable;
    bool initDone;
 }cpapApp_State_s;
 
typedef struct
{
    float32_t minimum_pressure;    /* minimum rpm */
    float32_t maximum_pressure;    /* maximum rpm */
    float32_t target_pressure_l_cmh2o; /* target pressure */ 
    float32_t target_pressure_h_cmh2o; /* target pressure */ 
    float32_t target_pressure;
    float32_t target_speed_l;
    float32_t target_speed_h;
    float32_t target_speed;
    uint8_t   low_press_time;
    uint8_t   high_press_time;
    uint8_t ramp_rate;  /* target pressure ramp rate control*/
    cpapApp_state cpap_state;  /* cpap operation status */
    cpapApp_mode cpap_mode;
    uint8_t cpap_update_flag;
}cpapApp_Input_s;


typedef struct
{   bool      cpap_app_enable;
    cpapApp_mode cpap_mode;
    float32_t meas_flow_rate;      /* measured flow rate */
    float32_t motor_speed_rpm;     /* motor running speed  */
    float32_t meas_pressure_cmh2o; /* measured pressure */
    float32_t meas_pressure_flt; /* measured pressure */
    float32_t meas_pressure_flt_prev; /* measured pressure */
}cpapApp_Output_s;


/*******************************************************************************
 * Interface variables
 *******************************************************************************/

extern cpapApp_Input_s cpapApp_Input_gds;
extern cpapApp_Output_s cpapApp_Output_gds;
extern cpapApp_State_s cpapApp_State_gds;

/*******************************************************************************
 Interface Functions
 *******************************************************************************/



void cpap_UpdateIOdata(cpapApp_Input_s *const cpapApp_Input,cpapApp_Output_s *const cpapApp_Output);


void cpap_ApplicationRun(cpapApp_Input_s *const cpapApp_Input);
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

void cpap_AplicationInit(cpapApp_Input_s *const cpapApp_Input);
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

void cpap_AplicationDisable(cpapApp_Input_s *const cpapApp_Input);


void TIMER2_InterruptSvcRoutine(uint32_t status, uintptr_t context);

#endif //CPAP_APP_H

/**
 End of File
*/
