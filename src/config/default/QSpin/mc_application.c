/**
 * @file application.c
 *
 * @brief 
 *   Application source file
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
 * Copyright (C) 2022 Microchip Technology Inc. and its subsidiaries.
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


/*******************************************************************************
Headers inclusions
 *******************************************************************************/
#include "mc_application.h"

/*******************************************************************************
 * Constants
 *******************************************************************************/

/*******************************************************************************
 Private data-types
 *******************************************************************************/


/*******************************************************************************
 Private variables
 *******************************************************************************/
static button_response_t  mcAppI_StartStopButton_gds;
static button_response_t  mcAppI_DirectionButton_gds;
static uint32_t mcAppI_1msSyncCounter_gdu32;
static uintptr_t dummyForMisra;
static uint8_t runStatus = 0u;


/*******************************************************************************
 Interface variables
 *******************************************************************************/
cpapApp_Input_s cpapApp_Input_gds;
cpapApp_Output_s cpapApp_Output_gds;
cpapApp_State_s cpapApp_State_gds;
/*******************************************************************************
Macro Functions
*******************************************************************************/
/**
 * Constant value of 2/PI
 */


/*******************************************************************************
 Private Functions
 *******************************************************************************/
/**
 * @brief Start/stop button scan
 *
 * @details Controls motor start/stop based on button input.
 *
 * @param[in] None
 * @param[in/out] None
 * @param[out] None
 *
 * @return None
 */
__STATIC_INLINE void mcAppI_MotorStartStop(void)
{
    if( ((uint8_t)Cpap_Enable == runStatus) && (cpapApp_State_gds.foc_enable == false))
    {
        /** Start motor  */
        mcFocI_FieldOrientedControlEnable( &mcFocI_ModuleData_gds );


        /** Enable voltage source inverter */
        mcHalI_InverterPwmEnable();
        if (!cpapApp_State_gds.initDone)
        {
                cpap_AplicationInit(&cpapApp_Input_gds);
        }
       cpapApp_State_gds.foc_enable = true;
    }
    else if (((uint8_t)Cpap_Disable == runStatus) && (cpapApp_State_gds.foc_enable == true))
    {
        /** Start motor  */
        mcFocI_FieldOrientedControlDisable( &mcFocI_ModuleData_gds );

        /** Enable voltage source inverter */
        mcHalI_InverterPwmDisable();
    
        cpap_AplicationDisable(&cpapApp_Input_gds);
    }
    else {
        
        /* do nothing */
    }
}

/**
 * @brief Start/stop button scan
 *
 * @details Controls motor start/stop based on button input.
 *
 * @param[in] None
 * @param[in/out] None
 * @param[out] None
 *
 * @return None
 */
__STATIC_INLINE void mcAppI_MotorStartStop_Button(void)
{
    if(runStatus == (uint8_t)Cpap_Disable )
    {
        cpapApp_Input_gds.cpap_state = 1U;
        runStatus = 1U;
                /** Start motor  */
        mcFocI_FieldOrientedControlEnable( &mcFocI_ModuleData_gds );


        /** Enable voltage source inverter */
        mcHalI_InverterPwmEnable();
        cpapApp_State_gds.foc_enable = true;
    }
    else if ((uint8_t)Cpap_Enable == runStatus)
    {
        cpapApp_Input_gds.cpap_state = 0u;
        runStatus =0U;
                /** Start motor  */
        mcFocI_FieldOrientedControlDisable( &mcFocI_ModuleData_gds );

        /** Enable voltage source inverter */
        mcHalI_InverterPwmDisable();
    
    }
    else
    {
          /* No action required */
    }
}
/**
 * @brief Direction reverse button scan
 *
 * @details Reverses motor direction based on button input.
 *
 * @param[in] None
 * @param[in/out] None
 * @param[out] None
 *
 * @return None
 */
__STATIC_INLINE void mcAppI_DirectionReverse(void)
{
    if( 0u == runStatus )
    {
       /** Change state variable to toggle motor spin direction  */
       mcFocI_MotorDirectionChange(&mcFocI_ModuleData_gds);


        /** Set fault indicator */
        mcHal_DirectionIndication();
    }
}

/**
 * @brief 1 ms tasks handler
 *
 * @details Handles tasks to be executed every 1 ms.
 *
 * @param[in] None
 * @param[in/out] None
 * @param[out] None
 *
 * @return None
 */
__STATIC_INLINE void mcAppI_1msTasksHandler( void )
{

    cpapApp_Output_gds.motor_speed_rpm = mcFocI_ModuleData_gds.dOutput.elecSpeed;
    if(((tmcFoc_FocState_e)mcFoc_State_mds.FocState == FocState_CloseLoop) && (cpapApp_Input_gds.cpap_state == Cpap_Enable))
    {
        cpapApp_Output_gds.cpap_app_enable = true;
    }else
    {
        cpapApp_Output_gds.cpap_app_enable = false;
    }
    cpap_UpdateIOdata(&cpapApp_Input_gds, &cpapApp_Output_gds);
    if(cpapApp_Input_gds.cpap_mode == CPAP_OPENLOOP_CONTROL)
    {
      mcFocI_ModuleData_gds.dParameters.pressInputToRef = 1.0f;
      mcRefI_Pressure_Rpm_gdf32 = cpapApp_Input_gds.target_speed;
      if((cpapApp_Input_gds.ramp_rate >= 1U) && (cpapApp_Input_gds.ramp_rate <= 15U ))
      {
           mcRefI_RampRate_gdf32 = (float32_t)cpapApp_Input_gds.ramp_rate*1000.0f ;
      }else
      {
           mcRefI_RampRate_gdf32 = mcMotI_PMSM_gds.NratedInRpm / 4.0f ;
      }
     
      mcRef_State_mds.rampRate = mcRefI_RampRate_gdf32 *0.00005f;
    }else
    {
        mcFocI_ModuleData_gds.dParameters.pressInputToRef = 1.0f;  /* cpap_pressure_rpm */
        mcRefI_Pressure_Rpm_gdf32 = cpapApp_Input_gds.target_speed;
        mcRef_State_mds.rampRate = 1.0f;
        mcRefI_RampRate_gdf32 = mcMotI_PMSM_gds.NratedInRpm / 2.0f ;
        mcRef_State_mds.rampRate = mcRefI_RampRate_gdf32 *0.00005f;
    }
    
    runStatus = (uint8_t)cpapApp_Input_gds.cpap_state;
    mcAppI_StartStopButton_gds.inputVal = mcHalI_StartStopButtonState();
    mcUtils_ButtonResponse(&mcAppI_StartStopButton_gds, &mcAppI_MotorStartStop_Button);
    mcAppI_MotorStartStop();
    /** Direction button scan  */
    mcAppI_DirectionButton_gds.inputVal = mcHalI_DirectionButtonState();
    mcUtils_ButtonResponse(&mcAppI_DirectionButton_gds, &mcAppI_DirectionReverse);

    /** Field Oriented control - Slow Tasks */
    mcFocI_FieldOrientedControlSlow(&mcFocI_ModuleData_gds);
    cpap_ApplicationRun(&cpapApp_Input_gds);

}

/*******************************************************************************
 Interface Functions
 *******************************************************************************/



__STATIC_INLINE void mc_cpap_reference_init(void)

{
        mcFocI_ModuleData_gds.dParameters.pressInputToRef = 1.0f;
        mcRefI_RampRate_gdf32 = mcMotI_PMSM_gds.NratedInRpm / 2.0f ;
        mcRef_State_mds.rampRate = mcRefI_RampRate_gdf32 *0.00005f;
}
/**
 * @brief Application initialization
 *
 * @details Initializes the application.
 *
 * @param[in] None
 * @param[in/out] None
 * @param[out] None
 *
 * @return None
 */
void mcAppI_ApplicationInit( void )
{
    /** ADC end of conversion interrupt generation for FOC control */
    

    mcHalI_AdcInterruptDisable();
    mcHalI_AdcInterruptClear();

    /** Enable ADC interrupt for field oriented control */
    mcHalI_AdcCallBackRegister(  (ADCHS_CALLBACK)&mcAppI_AdcCalibrationIsr, (uintptr_t)dummyForMisra );
    mcHalI_AdcInterruptEnable( );
    

    /** Enable interrupt for fault detection */
    mcHalI_PwmCallbackRegister( (MCPWM_CH_CALLBACK)&mcAppI_OverCurrentReactionIsr, (uintptr_t)dummyForMisra );

    /** Enables PWM channels. */
    mcHalI_PwmTimerStart( );

    /** Disable PWM output */
    mcHalI_InverterPwmDisable();

    /** Set motor parameters */
    mcMotI_MotorParametersInit( &mcMotI_PMSM_gds);

    /** Initialize Current calculation */
    mcCurI_CurrentCalculationInit(&mcCurI_ModuleData_gds);

    /** Initialize Voltage measurement  */
    mcVolI_VoltageCalculationInit( &mcVolI_ModuleData_gds );

    /** Initialize PMSM motor control */
    mcFocI_FieldOrientedControlInit( &mcFocI_ModuleData_gds);
    cpap_AplicationInit(&cpapApp_Input_gds);
    mc_cpap_reference_init();

}

/**
 * @brief Over current reaction ISR
 *
 * @details Interrupt service routine for over current reaction.
 *
 * @param[in] status Status information
 * @param[in/out] context Interrupt context
 * @param[out] None
 *
 * @return None
 */
void mcAppI_OverCurrentReactionIsr( MCPWM_CH_STATUS status, uintptr_t context )
{
    /** Initialize PMSM motor control */
    mcFocI_FieldOrientedControlInit( &mcFocI_ModuleData_gds);

    /** Reset software modules */
    mcAppI_ApplicationReset();

    /** Enable voltage source inverter */
    mcHalI_InverterPwmDisable();

    /** Set fault indicator */
    mcHal_FaultIndicationSet();

}

/**
 * @brief Motor control application calibration ISR
 *
 * @details Interrupt service routine for motor control application calibration.
 *
 * @param[in] status ADC status information
 * @param[in/out] context Interrupt context
 * @param[out] None
 *
 * @return None
 */
void mcAppI_AdcCalibrationIsr( ADCHS_CHANNEL_NUM channel, uintptr_t context )
{
    tmcTypes_StdReturn_e returnStatus;

    /** ADC end of conversion interrupt generation for FOC control */
    mcHalI_AdcInterruptDisable();
    mcHalI_AdcInterruptClear();

    /** Read phase currents  */
    mcHalI_PhaseACurrentGet();
    mcHalI_PhaseBCurrentGet();

    /** Phase current offset measurement  */
    returnStatus = mcCurI_CurrentOffsetCalculation(&mcCurI_ModuleData_gds );

    /** Current sense amplifiers offset calculation */
    if( StdReturn_Complete == returnStatus )
    {
        mcHalI_AdcCallBackRegister( (ADCHS_CALLBACK)&mcAppI_AdcFinishedIsr, (uintptr_t)dummyForMisra );
    }
    else
    {
        /** For MISRA Compliance */
    }

    /** Calibration and monitoring update */
    X2Cscope_Update();

     /** ADC end of conversion interrupt generation for FOC control */
    mcHalI_AdcInterruptClear();
    mcHalI_AdcInterruptEnable();
}

/**
 * @brief ADC finished ISR
 *
 * @details Interrupt service routine for ADC finished tasks.
 *
 * @param[in] status ADC status information
 * @param[in/out] context Interrupt context
 * @param[out] None
 *
 * @return None
 */
void mcAppI_AdcFinishedIsr( ADCHS_CHANNEL_NUM channel, uintptr_t context )
{
    /** ADC interrupt disable  */
    mcHalI_AdcInterruptDisable();
    mcHalI_AdcInterruptClear();

    /** Read phase currents  */
    mcHalI_PhaseACurrentGet();
    mcHalI_PhaseBCurrentGet();


    /** Current calculation */
    mcCurI_CurrentCalculation(&mcCurI_ModuleData_gds);


    /** Initialize PMSM motor control */
    mcFocI_FieldOrientedControlFast( &mcFocI_ModuleData_gds);

    /** Set duty */
    mcHalI_InverterPwmSet(mcPwmI_Duty_gau16);

    /** Bus voltage calculation */
    mcVolI_VoltageCalculation( &mcVolI_ModuleData_gds );

    /** Read DC bus voltage */
    mcHalI_DcLinkVoltageGet();

    /** Read potentiometer input */
    mcHalI_PotentiometerInputGet();

    /** Calibration and monitoring update */
    X2Cscope_Update();

    /** Increment interrupt counter */
    mcAppI_1msSyncCounter_gdu32++;

    /** ADC interrupt clear  */
    mcHalI_AdcInterruptClear();
    mcHalI_AdcInterruptEnable();
}

/**
 * @brief Non-ISR tasks execution
 *
 * @details Executes non-interrupt service routine tasks.
 *
 * @param[in] None
 * @param[in/out] None
 * @param[out] None
 *
 * @return None
 */
void mcAppI_NonISRTasks( void )
{
    float32_t loopCount = 0.001f * (float32_t)(20000);
    if( mcAppI_1msSyncCounter_gdu32 >= (uint32_t)loopCount )
    {
        mcAppI_1msSyncCounter_gdu32 = 0u;
        mcAppI_1msTasksHandler();
    }

}

/**
 * @brief Application reset
 *
 * @details Resets the application.
 *
 * @param[in] None
 * @param[in/out] None
 * @param[out] None
 *
 * @return None
 */
void mcAppI_ApplicationReset( void )
{
    /** Voltage measurement  */
    mcVolI_VoltageCalculationReset( &mcVolI_ModuleData_gds );

    /** PMSM motor control */
    mcFocI_FieldOrientedControlReset( &mcFocI_ModuleData_gds);
}
