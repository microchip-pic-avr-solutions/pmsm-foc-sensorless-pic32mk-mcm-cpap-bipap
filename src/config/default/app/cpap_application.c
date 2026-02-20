/* ************************************************************************** */
/** @file
 *  @brief CPAP Application Source File
 *
 *  @company
 *      Company Name
 *
 *  @summary
 *      Implements CPAP control logic, flow/pressure acquisition, and
 *      communication with SFM and MPU modules.
 */
/* ************************************************************************** */

#include "cpap_application.h"
#include "mc_field_oriented_control.h" 



/*******************************************************************************
 Private data-types
 *******************************************************************************/

typedef struct
{
    bool enable;
    bool initDone;
    tmcUtils_PiControl_s bPIController;
}cpapPress_State_s;

/* ************************************************************************** */
/* Section: Macros & Constants                                                */
/* ************************************************************************** */




// Scaling
#define DATA_SCALING               10.0f

#define LPFLTR(x,y ,a)  (y) = ((y) + ((a) * ( (x) - (y))))
 /*******************************************************************************
 Private variables
 *******************************************************************************/
 
static cpapPress_State_s cpapPress_State_mds;

// Flags & counters

static uint32_t          mcAppI_10secCounter_gdu32;
static bool pressure_relief_flag = false;
bool leak_detection = false;
static uint16_t leak_detection_count = 0U;
static uint32_t start_counter = 0U; // pressure control delay count
static uintptr_t dummyForMisrac;
/*******************************************************************************
 Interface variables
 *******************************************************************************/





static void cpapPress_PiControlInit(cpapPress_State_s *cpapPress_State)
{
    cpapPress_State->bPIController.Kp = 24.239f;
    cpapPress_State->bPIController.Ki = 240.0f*CPAP_PRSS_SAMPLE_TIME;
    cpapPress_State->bPIController.Ymax = 3140.0f; // rad/sec
    cpapPress_State->bPIController.Ymin =0.0f;
    cpapPress_State->bPIController.Yo =0.0f;
    cpapPress_State->initDone = true;
    cpapPress_State->bPIController.deriv_filtered =0.0f;
    
}



/* ************************************************************************** */
/* ISR / Timer callback (registered with TMR2)                                */
/* ************************************************************************** */

void TIMER2_InterruptSvcRoutine(uint32_t status, uintptr_t context)
{
     mcAppI_10secCounter_gdu32++;
 
     cpap_CommunicationScheduler(cpapApp_Input_gds.cpap_state);
}


void cpap_UpdateIOdata(cpapApp_Input_s *const cpapApp_Input,cpapApp_Output_s *const cpapApp_Output)
{
    if(cpapMPU_Input_gds.data_update_flag)
    {   
        bool start_stop = cpapMPU_Input_gds.start_stop_input;

        if (start_stop == true)
        {
            cpapApp_Input->cpap_state = Cpap_Enable;
        }
        else
        {
            cpapApp_Input->cpap_state = Cpap_Disable;
        }
        cpapApp_Input->cpap_mode = cpapMPU_Input_gds.control_mode;

        if(((float32_t)cpapMPU_Input_gds.pressure_high < cpapApp_Input->maximum_pressure) && ((float32_t)cpapMPU_Input_gds.pressure_high > cpapApp_Input->minimum_pressure))
        {
            cpapApp_Input->target_pressure_h_cmh2o = (float32_t)cpapMPU_Input_gds.pressure_high;
        }else{
            cpapApp_Input->target_pressure_h_cmh2o = CPAP_INHALE_PRES_DFLT;
        }

        if((float32_t)cpapMPU_Input_gds.pressure_low < cpapApp_Input->minimum_pressure)
        {
            cpapApp_Input->target_pressure_l_cmh2o = CPAP_EXHALE_PRES_DFLT;
        }else{

            cpapApp_Input->target_pressure_l_cmh2o = (float32_t)cpapMPU_Input_gds.pressure_low;
        }

        cpapApp_Input->target_speed_l = (float32_t)cpapMPU_Input_gds.open_speed_ref_l;
        cpapApp_Input->target_speed_h = (float32_t)cpapMPU_Input_gds.open_speed_ref_h;
        if(cpapMPU_Input_gds.high_pressure_set_time > 1U)
        {
            cpapApp_Input->high_press_time = cpapMPU_Input_gds.high_pressure_set_time;
        }
        if(cpapMPU_Input_gds.low_pressure_set_time > 1U)
        {
            cpapApp_Input->low_press_time = cpapMPU_Input_gds.low_pressure_set_time;
        }
        
        cpapApp_Input->ramp_rate = cpapMPU_Input_gds.ramp_rate;
        cpapApp_Input->cpap_update_flag = 1U;
        cpapMPU_Input_gds.data_update_flag = false;
    }else if (cpapMPU_Output_gds.status == MPU_COMM_ERROR)
    {
        /* disable cpap input state */
    }else
    {
      /* do nothing*/
    }
    
     cpapApp_Output->meas_pressure_cmh2o = cpapSFM_Output_gds.meas_pressure;
     cpapApp_Output->meas_flow_rate = cpapSFM_Output_gds.meas_flow;
     cpapMPU_Output_gds.motor_speed = (int16_t)cpapApp_Output->motor_speed_rpm;
     cpapMPU_Output_gds.flow_rate = (int16_t)((float32_t)(cpapSFM_Output_gds.meas_flow * DATA_SCALING));
     cpapMPU_Output_gds.pressure = (int16_t)((float32_t)(cpapSFM_Output_gds.meas_pressure * DATA_SCALING));
     cpapMPU_Output_gds.temperature = (uint16_t)((float32_t)(cpapSFM_Output_gds.meas_temp * DATA_SCALING));
     cpapMPU_Output_gds.volume = (int16_t)((float32_t)(cpapSFM_Output_gds.volume * DATA_SCALING));
     cpapMPU_Output_gds.respiratory_rate = 60U/((uint8_t)(cpapApp_Input->high_press_time + cpapApp_Input->low_press_time));
}
// *****************************************************************************
// *****************************************************************************
// *****************************************************************************
// *****************************************************************************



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

void cpap_AplicationInit (cpapApp_Input_s *const cpapApp_Input)
{
        cpapApp_Input->target_speed_l = CPAP_INHALE_OPLSPEED_DFLT;
        cpapApp_Input->target_speed_h = CPAP_EXHALE_OPLSPEED_DFLT;
        cpapApp_Input->target_pressure_h_cmh2o = CPAP_INHALE_PRES_DFLT;
        cpapApp_Input->target_pressure_l_cmh2o = CPAP_EXHALE_PRES_DFLT;
        cpapApp_Input->minimum_pressure = CPAP_MIN_PRES;
        cpapApp_Input->maximum_pressure = CPAP_MAX_PRES;
        cpapApp_Input->high_press_time = 2U;
        cpapApp_Input->low_press_time = 2U;
        cpapApp_State_gds.foc_enable = false;
        cpapApp_State_gds.initDone = true;
        cpapApp_Output_gds.cpap_app_enable = false;
        cpapApp_Output_gds.meas_pressure_flt = 0.0f;
        cpapApp_Output_gds.meas_pressure_flt_prev = 0.0f;
        leak_detection = false;
        pressure_relief_flag = false;
        cpapPress_PiControlInit(&cpapPress_State_mds);
        cpap_CommunicationInit();
        TMR2_CallbackRegister(&TIMER2_InterruptSvcRoutine, (uintptr_t)dummyForMisrac);
        TMR2_Start();

}


void cpap_AplicationDisable(cpapApp_Input_s *const cpapApp_Input)
{
    cpapApp_Input->cpap_state = Cpap_Disable;
    cpapApp_State_gds.foc_enable = false;
    cpapApp_Output_gds.cpap_app_enable = false;
    pressure_relief_flag = false;
    start_counter = 0U;
    cpapPress_PiControlInit(&cpapPress_State_mds);
}

/**
 * @brief CPAP Application 
 *
 * @details CPAP application.
 *
 * @param[in] None
 * @param[in/out] None
 * @param[out] None
 *
 * @return None
 */

void cpap_ApplicationRun(cpapApp_Input_s *const cpapApp_Input)
{
    float32_t error;

 if (cpapApp_Output_gds.cpap_app_enable)
 {
     if((cpapApp_Input->cpap_mode == CPAP_PRESSURE_CONTROL) && (cpapMPU_Output_gds.cpap_status == (uint8_t)NORMAL_OPERATION))
     {
         if (leak_detection_count < CPAP_LEAK_TIMER_COUNT)
         {
             cpapApp_Output_gds.cpap_mode = cpapApp_Input->cpap_mode;
             leak_detection = false;
         }else
         {
             cpapApp_Output_gds.cpap_mode = CPAP_OPENLOOP_CONTROL;
             leak_detection = true;
         }
          
     }else if(cpapApp_Input->cpap_mode == CPAP_PRESSURE_CONTROL)
     {
         cpapApp_Output_gds.cpap_mode = CPAP_OPENLOOP_CONTROL;
         cpapApp_Input->target_speed_l = CPAP_INHALE_OPLSPEED_DFLT;
         cpapApp_Input->target_speed_h = CPAP_EXHALE_OPLSPEED_DFLT;
         pressure_relief_flag = false;
         start_counter =0U;
         cpapPress_State_mds.bPIController.Yo =0.0f;
     }
     else
     {
         cpapApp_Output_gds.cpap_mode = CPAP_OPENLOOP_CONTROL;
     }
 LPFLTR(cpapApp_Output_gds.meas_pressure_cmh2o, cpapApp_Output_gds.meas_pressure_flt, 0.05f);
 switch(cpapApp_Output_gds.cpap_mode)
 {
     case CPAP_OPENLOOP_CONTROL:
     case CPAP_VOLUME_CONTROL:
        if(mcAppI_10secCounter_gdu32 < ((uint32_t)cpapApp_Input->low_press_time*500U))
        {
            cpapApp_Input->target_speed = cpapApp_Input->target_speed_l;
        }else if (mcAppI_10secCounter_gdu32 < (((uint32_t)cpapApp_Input->high_press_time + (uint32_t)cpapApp_Input->low_press_time) *500U) )
        {
            cpapApp_Input->target_speed = cpapApp_Input->target_speed_h;
        }else
        {
            mcAppI_10secCounter_gdu32 =0U;
        } 
 
        if (leak_detection && (cpapApp_Output_gds.meas_pressure_flt > (CPAP_PRESS_LEAK_FACTOR * cpapApp_Output_gds.motor_speed_rpm * CPAP_RPM_PRESSURE_FACTOR_OPL)))
            {
                   leak_detection = false;
                   leak_detection_count = 0U;
                   start_counter =0U;
            }

        break;

     case CPAP_PRESSURE_CONTROL:
         
         if(pressure_relief_flag)
         {
            if(mcAppI_10secCounter_gdu32 < ((uint32_t)cpapApp_Input->low_press_time*500U))
            {
                cpapApp_Input->target_pressure = cpapApp_Input->target_pressure_l_cmh2o;
                
            }else if (mcAppI_10secCounter_gdu32 < (((uint32_t)cpapApp_Input->high_press_time + (uint32_t)cpapApp_Input->low_press_time) *500U) )
            {
                cpapApp_Input->target_pressure = cpapApp_Input->target_pressure_h_cmh2o;
                
            }else
            {
                mcAppI_10secCounter_gdu32 =0U;
            }

               if ( (cpapApp_Output_gds.motor_speed_rpm > 12000.0f) && (cpapApp_Output_gds.meas_pressure_flt < (CPAP_PRESS_LEAK_FACTOR * cpapApp_Output_gds.motor_speed_rpm * CPAP_RPM_PRESSURE_FACTOR_OPL)))
               {
                   leak_detection_count++;
                }else 
               {
                   leak_detection_count =0U;
               }
         }
         else 
         {
              cpapApp_Input->target_pressure = cpapApp_Input->target_pressure_l_cmh2o;
              if(start_counter > 5000U)
              {
                  mcAppI_10secCounter_gdu32 =0U; 
                  pressure_relief_flag = true;
                  start_counter =0U;
                  cpapPress_State_mds.bPIController.Ymax = 3140.0f; // rad/sec
              }else
              {
                  cpapPress_State_mds.bPIController.Ymax = 1200.0f;
                  start_counter++;
              }

         }

            if ((mcAppI_10secCounter_gdu32 % 4U) == 0U) // pressure output update at every 4 msec
            {
           
            error = cpapApp_Input->target_pressure - cpapApp_Output_gds.meas_pressure_flt;    
            mcUtils_PiControl( error, &cpapPress_State_mds.bPIController);
            }
            cpapApp_Input->target_speed = (cpapPress_State_mds.bPIController.Yo)* RAD_TO_RPM_FACTOR;
        

         break;
     default:
         /* Do nothing*/
         break;
         
 }
 }else
 {
     mcAppI_10secCounter_gdu32 =0U; 
 }


}
/*******************************************************************************
 End of File
*/