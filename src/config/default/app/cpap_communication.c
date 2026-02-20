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

#include "cpap_communication.h"




/*******************************************************************************
 Private data-types
 *******************************************************************************/


/* ************************************************************************** */
/* Section: Macros & Constants                                                */
/* ************************************************************************** */

// Pressure / Flow conversions
#define PRESSURE_MBAR_CMH2O_FACTOR   (1.01970f)   // [mbar -> cmH2O]
#define PRESSURE_STD_CMH2O           (1033.22745f)
#define TEMPERATURE_STD_K            (273.15f)

// Flow integration
#define FLOWRATE_SAMPLETIME_S        (float32_t)(0.002f)
#define FLOWRATE_SAMPLES_NUM       (uint8_t)250U

// MPU communication
#define MPU_RX_LEN 16U

 /*******************************************************************************
 Private variables
 *******************************************************************************/
 
// Communication buffers
static uint8_t sfm_TxBuffer[20U];
static uint8_t sfm_RxBuffer[20U];
static uint8_t mpu_TxBuffer[20U];
static uint8_t mpu_RxBuffer[20U];
static uint8_t press_limits[4U] = {0x02U, 0x00U, 0x00U, 0x56U};

// Transfer/Receive status
static volatile uint8_t sfm_cmd_tx_len = 0U;
static volatile uint8_t sfm_data_rx_len = 0U;
static volatile uint8_t mpu_data_tx_len = 0U;

// State machines
static  SFM_STATES sfm_state = SFM_STATE_GET_RST_CMD;
static  CPAP_TRANSFER_STATUS sfmTransferStatus = CPAP_TRANSFER_STATUS_IDLE;
static  CPAP_RECEIVE_STATUS  sfmReceiveStatus = CPAP_RECEIVE_STATUS_IDLE;
static  CPAP_TRANSFER_STATUS mpuTransferStatus = CPAP_TRANSFER_STATUS_IDLE;
static  CPAP_RECEIVE_STATUS  mpuReceiveStatus = CPAP_RECEIVE_STATUS_IDLE;

//
static uint16_t          sfm_wait_counter = 0U;
static uint32_t          mpu_comm_counter = 0U;

// Flow/Volume
static float32_t actual_AirFlow[FLOWRATE_SAMPLES_NUM];

/*******************************************************************************
 Interface variables
 *******************************************************************************/
cpapSFM_Input_s cpapSFM_Input_gds;
cpapSFM_Output_s cpapSFM_Output_gds;
cpapMPU_Input_s cpapMPU_Input_gds;
cpapMPU_Output_s cpapMPU_Output_gds;


/**
 * @brief Calculate CRC8 using polynomial 0x31.
 */

static uint8_t SFM_CRC8_POLY31(const uint8_t *data, uint8_t len) {
    uint8_t crc = 0x00U;  // Init value
    for (uint8_t i = 0U; i < len; i++) {
        crc ^= data[i];
        for (uint8_t b = 0U; b < 8U; b++) {
            if ((crc & 0x80U) != 0U) {
                crc = (uint8_t)(((uint8_t)(crc << 1U)) ^ 0x31U);  // Polynomial 0x31
            } else {
                crc <<= 1U;
            }
        }
    }
    return crc;  // No final XOR
}

/**
 * @brief Trapezoidal integration of flow samples to compute volume [mL].
 */
static void FlowToVolumeIntegrator(const float32_t *flow, size_t N)
{
    float32_t V = 0.0f;
    for (size_t i = 0U; i < (N - 1U); i++) {
        V += 0.5f * (flow[i] + flow[i + 1U]) * FLOWRATE_SAMPLETIME_S;
    }
    cpapSFM_Output_gds.volume = V * 1000.0f;  // [mL]
}

/**
 * @brief Compute corrected airflow and integrate to volume.
 */
static void CPAP_CalcAirFlowVolume(void)
{
    static uint8_t idx = 0U;
    idx %= FLOWRATE_SAMPLES_NUM;

    float32_t flow = cpapSFM_Output_gds.meas_flow *
                     ((cpapSFM_Output_gds.meas_temp + TEMPERATURE_STD_K) / TEMPERATURE_STD_K);

    flow *= PRESSURE_STD_CMH2O / (cpapSFM_Output_gds.meas_pressure + PRESSURE_STD_CMH2O);

    actual_AirFlow[idx] = flow / 60.0f;  // [L/s]
    FlowToVolumeIntegrator(actual_AirFlow, FLOWRATE_SAMPLES_NUM);

    idx++;
}


/* Packs SFM command into buffer and triggers DMAC TX on channel 0 */

static void SFM_SendCommand(uint8_t cmd, uint8_t crc, uint8_t* extraData, uint8_t extraLen)
{
    
    volatile uint32_t * const destPtr_sfm = &U3TXREG;
    sfm_TxBuffer[0U] = SFM_FLOW_SENSOR_SLAVE_ADDR;
    sfm_TxBuffer[1U] = cmd;

    if ((extraData != NULL) && (extraLen > 0U))
    {
        (void)memcpy(&sfm_TxBuffer[2U], extraData,  (size_t)extraLen);
    }
    else
    {
        sfm_TxBuffer[2] = 0x00U;
        sfm_TxBuffer[3] = crc;
    }

    sfm_cmd_tx_len = 2U + ((extraData != NULL) ? extraLen : 2U);
    (void)DMAC_ChannelTransfer(DMAC_CHANNEL_0, &sfm_TxBuffer, (size_t)sfm_cmd_tx_len, (const void *)destPtr_sfm, 1U, 1U);
}

/* ************************************************************************** */
/* ISR / Timer callback (registered with TMR2)                                */
/* ************************************************************************** */
void cpap_CommunicationScheduler(cpapApp_state cpap_status)
{
    uint16_t temp;
    uint8_t mpuStatus;
    uint8_t sfmStatus;
    uint8_t leakStatus;
    CPAP_RECEIVE_STATUS status = sfmReceiveStatus;
    volatile uint32_t * const srcPtr_mpu = &U2RXREG;
    volatile uint32_t * const destPtr_sfm = &U3TXREG;
    volatile uint32_t * const destPtr_mpu = &U2TXREG;
    
     /* ---------- SFM state/timeout management ---------- */
    if ((status == CPAP_RECEIVE_STATUS_ERROR) || (status == CPAP_RECEIVE_STATUS_IN_PROGRESS))
    {
        sfm_wait_counter++;

        if (sfm_wait_counter > 50U)
        {
            // Hard reset
            DMAC_ChannelDisable(DMAC_CHANNEL_1);
            sfmReceiveStatus = CPAP_RECEIVE_STATUS_IDLE;
            sfmTransferStatus = CPAP_TRANSFER_STATUS_IDLE;
            cpapSFM_Output_gds.status = SFM_COMM_ERROR;
            sfm_state = SFM_STATE_GET_RST_CMD;
            sfm_wait_counter = 0U;
            
        }
        else if ((sfm_wait_counter > 10U) && ((sfm_wait_counter % 10U) == 1U))
        {
           // Retry current command every 10 ticks (11, 21, 31, 41)
            DMAC_ChannelDisable(DMAC_CHANNEL_1);
            (void)DMAC_ChannelTransfer(DMAC_CHANNEL_0, &sfm_TxBuffer, (size_t)sfm_cmd_tx_len, (const void *)destPtr_sfm, 1U, 1U);
            sfmReceiveStatus = CPAP_RECEIVE_STATUS_IDLE;
            sfmTransferStatus = CPAP_TRANSFER_STATUS_IDLE;
        }else
        {
            /* MISRA C Compliance*/
        }
    }else
    {
         /* ---------- SFM state machine: issue next command based on state ---------- */
       
        switch (sfm_state)
        {
            case SFM_STATE_GET_RST_CMD:
                SFM_SendCommand(SFM_GET_RST_CMD, 0x06U, NULL, 0U);
                break;

            case SFM_STATE_WAIT_RST_COMPLETE:
               
                if (sfm_wait_counter ==0U){
                      sfm_state =SFM_STATE_GET_START_CMD;
                }else
                {
                   sfm_wait_counter--;
                }
                break;

            case SFM_STATE_GET_START_CMD:
                SFM_SendCommand(SFM_GET_START_CMD, 0x2BU, NULL, 0U);
                break;
                
            case SFM_STATE_GET_SWV_CMD:
                SFM_SendCommand(SFM_GET_SWV_CMD, 0xB2U, NULL, 0U);
                break;

            case SFM_STATE_GET_PRESSURE_LIMITS_CMD:        
                SFM_SendCommand(SFM_GET_PRESS_LIM_CMD, 0U, press_limits, 4U);
                break;
                
            case SFM_STATE_GET_PRESSURE_CMD:
                SFM_SendCommand(SFM_GET_PRESS_CMD, 0xE8U, NULL, 0U);
                break;

            case SFM_STATE_GET_FLOW_CMD:
                SFM_SendCommand(SFM_GET_FLOW_CMD, 0x28U, NULL, 0U);
                break;
            case SFM_STATE_GET_PRES_FLOW_CMD:
                SFM_SendCommand(SFM_GET_PRESS_FLOW_CMD, 0x85U, NULL, 0U);
                break;
            case SFM_STATE_GET_TEMP_CMD:
                SFM_SendCommand(SFM_GET_TEMP_FORCE_CMD, 0x32U, NULL, 0U);
                break;

            default:
                       /* Do nothing*/
                break;
        }
        
    }
   mpuStatus  = (uint8_t)cpapMPU_Output_gds.status;
   sfmStatus  = (uint8_t)cpapSFM_Output_gds.status;
   leakStatus = (leak_detection == true) ? 1u : 0u;
   cpapMPU_Output_gds.cpap_status =  (uint8_t)(mpuStatus | sfmStatus | leakStatus);
     /* Initiate MPU data transfer at 100Hz*/
 if(((mpu_comm_counter % 25U) == 0U) && (cpap_status == Cpap_Enable))
 {
     mpu_TxBuffer[0] = 0xAAU;
     mpu_TxBuffer[1] = 0x55U;
     temp = (uint16_t)cpapMPU_Output_gds.motor_speed;
     mpu_TxBuffer[2] = (uint8_t)(temp & 0x00FFU);
     mpu_TxBuffer[3] = (uint8_t)((uint16_t)(temp >> 8U) & 0x00FFU);
     temp = (uint16_t)cpapMPU_Output_gds.flow_rate;
     mpu_TxBuffer[4] = (uint8_t)(temp & 0x00FFU);
     mpu_TxBuffer[5] = (uint8_t)((uint16_t)(temp >> 8U) & 0x00FFU);
     temp = (uint16_t)cpapMPU_Output_gds.pressure;
     mpu_TxBuffer[6] = (uint8_t)(temp & 0x00FFU);
     mpu_TxBuffer[7] = (uint8_t)((uint16_t)(temp >> 8U) & 0x00FFU);
   
     mpu_TxBuffer[8] = (uint8_t)(cpapMPU_Output_gds.temperature & 0x00FFU);
     mpu_TxBuffer[9] = (uint8_t)((uint16_t)(cpapMPU_Output_gds.temperature >> 8U) & 0x00FFU);
     temp = (uint16_t)cpapMPU_Output_gds.volume;
     mpu_TxBuffer[10] = (uint8_t)(temp & 0x00FFU);
     mpu_TxBuffer[11] = (uint8_t)((uint16_t)(temp >> 8U) & 0x00FFU);
     mpu_TxBuffer[12] = (uint8_t)(cpapMPU_Output_gds.respiratory_rate);
     mpu_TxBuffer[13] = (uint8_t)(cpapMPU_Output_gds.cpap_status);
     mpu_TxBuffer[14] = 0xFCU;
     mpu_TxBuffer[15] = 0xCFU;
     mpu_data_tx_len =16U;
     (void)DMAC_ChannelTransfer(DMAC_CHANNEL_2, &mpu_TxBuffer, (size_t)mpu_data_tx_len, (const void *)destPtr_mpu, 1U, 1U);
     
 }
 
     /* ---------- MPU receive monitoring & RX restart ---------- */
 if((cpap_status == Cpap_Enable) && (mpuReceiveStatus == CPAP_RECEIVE_STATUS_SUCCESS))
 {
     /* mark packet in-progress, reset counter to wait for next packet */
     mpuReceiveStatus = CPAP_RECEIVE_STATUS_IN_PROGRESS;
     mpu_comm_counter = 0U;
     cpapMPU_Output_gds.status = NORMAL_OPERATION;
 }else if((cpap_status == Cpap_Enable) && ((mpuReceiveStatus == CPAP_RECEIVE_STATUS_IN_PROGRESS) || (mpuReceiveStatus == CPAP_RECEIVE_STATUS_ERROR)))
 {
      mpu_comm_counter++;
      if(mpu_comm_counter > 10000U)
      {
          cpapMPU_Output_gds.status = MPU_COMM_ERROR;
          /* Start DMA RX if no packet for long time */
          (void)DMAC_ChannelTransfer(DMAC_CHANNEL_3, (const void *)srcPtr_mpu, 1U, &mpu_RxBuffer, (uint8_t)MPU_RX_LEN, 1U);
      }else
        {
            /* MISRA C Compliance */
        }
 }else
 {
     /* MISRA C Compliance */
 }


}

/* SFM TX complete callback */

void SFM_Callback_Tx(DMAC_TRANSFER_EVENT status, uintptr_t context)
{
    volatile uint32_t * const srcPtr_sfm = &U3RXREG;
    if(status == DMAC_TRANSFER_EVENT_COMPLETE)
    {
        uint8_t expected_rx_len = 0U;
        sfmTransferStatus = CPAP_TRANSFER_STATUS_SUCCESS;
        IEC2SET = (uint32_t)_IEC2_DMA1IE_MASK;
        switch (sfm_state)
        {
            case SFM_STATE_GET_RST_CMD:
            case SFM_STATE_WAIT_RST_COMPLETE:
                expected_rx_len = 0U; 
                sfm_data_rx_len =4U;
                (void)DMAC_ChannelTransfer(DMAC_CHANNEL_1, (const void *)srcPtr_sfm, 1U, &sfm_RxBuffer, (size_t)sfm_data_rx_len, 1U);
                sfm_state = SFM_STATE_WAIT_RST_COMPLETE;
                break;
            case SFM_STATE_GET_START_CMD:
            case SFM_STATE_READ_START:
                expected_rx_len = 4U; 
                sfm_state = SFM_STATE_READ_START;
                break;
            case SFM_STATE_GET_SWV_CMD:
            case SFM_STATE_READ_SWV:
                expected_rx_len = 7U; 
                sfm_state = SFM_STATE_READ_SWV;
                break;
            case SFM_STATE_GET_PRESSURE_LIMITS_CMD: 
            case SFM_STATE_READ_PRESSURE_LIMITS:
                expected_rx_len = 13U; 
                sfm_state = SFM_STATE_READ_PRESSURE_LIMITS;
                break;
            case SFM_STATE_GET_PRESSURE_CMD:  
            case SFM_STATE_READ_PRESSURE:
                expected_rx_len = 6U; 
                sfm_state = SFM_STATE_READ_PRESSURE;
                break;
            case SFM_STATE_GET_FLOW_CMD:
            case SFM_STATE_READ_FLOW:
                expected_rx_len = 8U; 
                sfm_state = SFM_STATE_READ_FLOW;
                break;
            case SFM_STATE_GET_PRES_FLOW_CMD:
            case SFM_STATE_READ_PRES_FLOW:
                expected_rx_len = 10U; 
                sfm_state = SFM_STATE_READ_PRES_FLOW;
                break;
            case SFM_STATE_GET_TEMP_CMD: 
            case SFM_STATE_READ_TEMP:
                expected_rx_len = 6U; 
                sfm_state = SFM_STATE_READ_TEMP;
                break;
            default: 
                expected_rx_len = 0U; 
                break;
        }

        if (expected_rx_len > 0U)
        {
            sfm_data_rx_len = expected_rx_len;
            (void)DMAC_ChannelTransfer(DMAC_CHANNEL_1, (const void *)srcPtr_sfm, 1U, &sfm_RxBuffer, (size_t)sfm_data_rx_len, 1U);
            sfmReceiveStatus = CPAP_RECEIVE_STATUS_IN_PROGRESS;
        }
        else 
        {
            /* do nothing */
        }
    }
    else
    {
        sfmTransferStatus = CPAP_TRANSFER_STATUS_ERROR;
    }
    
    
}

/* SFM RX complete callback */
void SFM_Callback_Rx(DMAC_TRANSFER_EVENT status, uintptr_t context)
{
    float32_t temp;
    volatile uint32_t * const srcPtr_sfm = &U3RXREG;
    uint8_t crcCalculated,crcReceived;
    
    if(status == DMAC_TRANSFER_EVENT_COMPLETE)
    {
        crcCalculated = SFM_CRC8_POLY31(sfm_RxBuffer, sfm_data_rx_len-1U);
        crcReceived = sfm_RxBuffer[sfm_data_rx_len-1U];
        if (crcReceived == crcCalculated)
        {
            sfmReceiveStatus = CPAP_RECEIVE_STATUS_SUCCESS;
            
            sfm_wait_counter = 0U;
             switch (sfm_state)
             {
                case SFM_STATE_READ_RST:
                case SFM_STATE_WAIT_RST_COMPLETE:    
                    sfm_state = SFM_STATE_WAIT_RST_COMPLETE; 
                    sfm_wait_counter = 5U;
                    break;                
                case SFM_STATE_READ_START:
                    sfm_state = SFM_STATE_GET_SWV_CMD; 
                    break;
                case SFM_STATE_READ_SWV:
                    sfm_state = SFM_STATE_GET_PRESSURE_LIMITS_CMD; 
                    break;
                case SFM_STATE_READ_PRESSURE_LIMITS:
                    cpapSFM_Input_gds.min_sfmpressure = (int16_t)((uint16_t)((uint16_t)sfm_RxBuffer[4] | (uint16_t)((uint16_t)sfm_RxBuffer[5] << 8U)));
                    cpapSFM_Input_gds.max_sfmpressure = (int16_t)((uint16_t)((uint16_t)sfm_RxBuffer[6] | (uint16_t)((uint16_t)sfm_RxBuffer[7] << 8U)));
                    cpapSFM_Input_gds.digout_min_pressure = (int16_t)((uint16_t)((uint16_t)sfm_RxBuffer[8] | (uint16_t)((uint16_t)sfm_RxBuffer[9] << 8U))); 
                    cpapSFM_Input_gds.digout_max_pressure = (int16_t)((uint16_t)((uint16_t)sfm_RxBuffer[10] | (uint16_t)((uint16_t)sfm_RxBuffer[11] << 8U))); 
                    cpapSFM_Input_gds.sensitivity_p = (((float32_t)cpapSFM_Input_gds.digout_max_pressure - (float32_t)cpapSFM_Input_gds.digout_min_pressure)/( (float32_t)cpapSFM_Input_gds.max_sfmpressure - (float32_t)cpapSFM_Input_gds.min_sfmpressure));
                    sfm_state = SFM_STATE_GET_PRESSURE_CMD;
                     cpapSFM_Output_gds.status = NORMAL_OPERATION;
                    break;
                case SFM_STATE_READ_PRESSURE:
                    cpapSFM_Input_gds.meas_pressure_raw = (int16_t)((uint16_t)((uint16_t)sfm_RxBuffer[3] | (uint16_t)((uint16_t)sfm_RxBuffer[4] << 8U)));
                    temp = (((float32_t)cpapSFM_Input_gds.meas_pressure_raw - (float32_t)cpapSFM_Input_gds.digout_min_pressure)/( (float32_t)cpapSFM_Input_gds.sensitivity_p))+  (float32_t)cpapSFM_Input_gds.min_sfmpressure;
                    cpapSFM_Output_gds.meas_pressure = temp*PRESSURE_MBAR_CMH2O_FACTOR;
                    sfm_state = SFM_STATE_GET_FLOW_CMD; 
                     cpapSFM_Output_gds.status = NORMAL_OPERATION;
                    break;
                case SFM_STATE_READ_FLOW:
                    cpapSFM_Input_gds.meas_flow_raw = (int32_t)((uint32_t)((uint32_t)sfm_RxBuffer[3] | ((uint32_t)sfm_RxBuffer[4] << 8U) | ((uint32_t)sfm_RxBuffer[5]<< 16U) | ((uint32_t)sfm_RxBuffer[6] << 24U )));
                    cpapSFM_Output_gds.meas_flow = (float32_t)cpapSFM_Input_gds.meas_flow_raw /1000.0f;
                    CPAP_CalcAirFlowVolume();
                    sfm_state = SFM_STATE_GET_TEMP_CMD; 
                     cpapSFM_Output_gds.status = NORMAL_OPERATION;
                    break;
                 case SFM_STATE_READ_PRES_FLOW:
                    cpapSFM_Input_gds.meas_flow_raw = (int32_t)((uint32_t)((uint32_t)sfm_RxBuffer[3] | ((uint32_t)sfm_RxBuffer[4] << 8U) | ((uint32_t)sfm_RxBuffer[5]<< 16U) | ((uint32_t)sfm_RxBuffer[6] << 24U )));
                    cpapSFM_Output_gds.meas_flow = (float32_t)cpapSFM_Input_gds.meas_flow_raw /1000.0f;
                    CPAP_CalcAirFlowVolume();
                    cpapSFM_Input_gds.meas_pressure_raw = (int16_t)((uint16_t)((uint16_t)sfm_RxBuffer[7] | (uint16_t)(((uint16_t)sfm_RxBuffer[8]) << 8U)));
                    temp = (((float32_t)cpapSFM_Input_gds.meas_pressure_raw - (float32_t)cpapSFM_Input_gds.digout_min_pressure)/( (float32_t)cpapSFM_Input_gds.sensitivity_p))+  (float32_t)cpapSFM_Input_gds.min_sfmpressure;
                    cpapSFM_Output_gds.meas_pressure = temp*PRESSURE_MBAR_CMH2O_FACTOR;
                     sfm_state = SFM_STATE_GET_TEMP_CMD; 
                      cpapSFM_Output_gds.status = NORMAL_OPERATION;
                     break;
                case SFM_STATE_READ_TEMP:
                    cpapSFM_Input_gds.meas_temp_raw = (int16_t)((uint16_t)((uint16_t)sfm_RxBuffer[3] | (uint16_t)((uint16_t)sfm_RxBuffer[4] << 8U)));
                    if((uint16_t)cpapSFM_Input_gds.meas_temp_raw < 8000U){
                         cpapSFM_Output_gds.meas_temp = (float32_t)cpapSFM_Input_gds.meas_temp_raw/100.0f;
                    }
                    sfm_state = SFM_STATE_GET_PRES_FLOW_CMD; 
                     cpapSFM_Output_gds.status = NORMAL_OPERATION;
                    break;
                 default:
                              /* Do nothing*/
                    break;
             }
        }else{
            
            if ((sfm_RxBuffer[1] & 0x8U)!= 0U)
            {
                sfm_data_rx_len = 5U - sfm_data_rx_len;
                IFS2CLR = (uint32_t)_IFS2_DMA1IF_MASK;
                (void)DMAC_ChannelTransfer(DMAC_CHANNEL_1, (const void *)srcPtr_sfm, 1U, &sfm_RxBuffer, (size_t)sfm_data_rx_len, 1U);
              
                
            }
        }
    }
    else
    {
        sfmReceiveStatus = CPAP_RECEIVE_STATUS_ERROR;
    }
}
 
/* MPU TX callback */

void MPU_Callback_Tx(DMAC_TRANSFER_EVENT status, uintptr_t context)
{
    if(status == DMAC_TRANSFER_EVENT_COMPLETE)
    {
        mpuTransferStatus = CPAP_TRANSFER_STATUS_SUCCESS;
         
    }else
    {
        mpuTransferStatus = CPAP_TRANSFER_STATUS_ERROR;
    }
    
}

/* MPU RX callback */
void MPU_Callback_Rx(DMAC_TRANSFER_EVENT status, uintptr_t context)
{
    uint8_t temp;
    volatile uint32_t * const srcPtr_mpu = &U2RXREG;
    if(status == DMAC_TRANSFER_EVENT_COMPLETE)
    {
        mpuReceiveStatus = CPAP_RECEIVE_STATUS_SUCCESS;
        if((mpu_RxBuffer[0]== 0xAAU) && (mpu_RxBuffer[15] == 0xCFU) &&(mpu_RxBuffer[2]!=0x2U))
        {
            cpapMPU_Input_gds.start_stop_input = (mpu_RxBuffer[2] & 0x1U);
            temp = mpu_RxBuffer[3]; 
            switch (temp)
            {
                case 1u:
                    cpapMPU_Input_gds.control_mode = CPAP_VOLUME_CONTROL;
                    break;

                case 2u:
                    cpapMPU_Input_gds.control_mode = CPAP_PRESSURE_CONTROL;
                    break;

                default:
                    cpapMPU_Input_gds.control_mode = CPAP_OPENLOOP_CONTROL; /* safe fallback */
                    break;
            }
            cpapMPU_Input_gds.volume = mpu_RxBuffer[4];
            cpapMPU_Input_gds.pressure_low = mpu_RxBuffer[5];
            cpapMPU_Input_gds.pressure_high = mpu_RxBuffer[6];
            cpapMPU_Input_gds.low_pressure_set_time = mpu_RxBuffer[7];
            cpapMPU_Input_gds.high_pressure_set_time = mpu_RxBuffer[8];
            cpapMPU_Input_gds.open_speed_ref_l = (uint16_t)mpu_RxBuffer[9] | (uint16_t)((uint16_t)mpu_RxBuffer[10] << 8U);
            cpapMPU_Input_gds.open_speed_ref_h = (uint16_t)mpu_RxBuffer[11] | (uint16_t)((uint16_t)mpu_RxBuffer[12] << 8U);
            cpapMPU_Input_gds.ramp_rate = mpu_RxBuffer[13];
            cpapMPU_Input_gds.data_update_flag = true;
        }
        
    }else
    {
        mpuReceiveStatus = CPAP_RECEIVE_STATUS_ERROR;
    }
    
    (void)DMAC_ChannelTransfer(DMAC_CHANNEL_3, (const void *)srcPtr_mpu, 1U, &mpu_RxBuffer, (uint8_t)MPU_RX_LEN, 1U);
}


// *****************************************************************************
// *****************************************************************************
// *****************************************************************************
// *****************************************************************************

void cpap_SFM_Init(void)
{
    
    DMAC_ChannelCallbackRegister(DMAC_CHANNEL_0, &SFM_Callback_Tx, 0U);
    DMAC_ChannelCallbackRegister(DMAC_CHANNEL_1, &SFM_Callback_Rx, 0U);
    
  }


void cpap_SFM_Disable(void)
{
    TMR2_Stop();
}

void cpap_MPU_CommmInit(void)
{
    volatile uint32_t * const srcPtr_mpu = &U2RXREG;
    DMAC_ChannelCallbackRegister(DMAC_CHANNEL_2, &MPU_Callback_Tx, 0U);
    DMAC_ChannelCallbackRegister(DMAC_CHANNEL_3, &MPU_Callback_Rx, 0U);
    (void)DMAC_ChannelTransfer(DMAC_CHANNEL_3, (const void *)srcPtr_mpu, 1U, &mpu_RxBuffer, (uint8_t)MPU_RX_LEN, 1U);
}

void cpap_CommunicationInit(void)
{
    cpap_SFM_Init();
    cpap_MPU_CommmInit();
}
/*******************************************************************************
 End of File
*/