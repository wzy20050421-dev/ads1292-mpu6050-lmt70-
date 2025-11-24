#include "sys.h"         
#include "delay.h"       
#include "led.h"       
#include "ADS1292.h"
#include "Timer.h"
#include "dma.h"
#include "lcd_init.h"
#include "lcd.h"
#include "UI.h"
#include "math.h"
#include "key.h"
#include "arm_math.h"
#include "fdacoefs.h"
#include "ECG_ANA.h"

// --- 新增头文件 ---
#include "lmt70.h"
#include "adc.h"
#include "mpu6050.h"
#include "stepAlgorithm.h" // 引用简化后的头文件
#include <stdio.h> 

// --- 原有全局变量 ---
s32 p_Temp[2]; 
s32 get_volt(u32 num);
__IO uint16_t ADCConvertedValue;
osc_window ecg_win;
extern __IO uint32_t sys_tick; 
uint32_t led_tick = 0; 
uint32_t ecg_tick = 0; 
int32_t ecg_sum_temp = 0; 
uint32_t ecg_sum_count = 0; 
int32_t ecg_avr = 0; 
int32_t ecg_fir_res; 
uint32_t ecg_x_value = 0; 
uint8_t ecg_x_ratio = 5; 
uint8_t heart_rate = 0; 
uint8_t filter_enable = 1; 

// --- 新增全局变量 ---
// MPU6050 & 计步相关
uint32_t mpu_tick = 0;      
accValue_t accValue;        
sportsInfo_t userSportsInfo; // 现在只包含 distance 和 stepCount
timeStamp_t stepTime;       
short aacx,aacy,aacz;       

// LMT70 相关
uint32_t temp_tick = 0;     
double current_temp = 0;    
u8 display_buf[20];         

// LMT70 温度计算
double Calculate_LMT70_Temp(u16 adc_val) {
    double Voltage = (double)adc_val * (3.3 / 4096.0) * 1000.0; 
    double temp = -1.809628e-9 * pow(Voltage, 3) - 3.325395e-6 * pow(Voltage, 2) - 0.1814103 * Voltage + 205.5894;
    return temp;
}

// 更新时间戳
void Update_Step_Time(uint32_t tick_ms) {
    uint32_t total_sec = tick_ms / 1000;
    stepTime.hour = (total_sec / 3600) % 24;
    stepTime.minute = (total_sec % 3600) / 60;
    stepTime.second = total_sec % 60;
    stepTime.twentyMsCount = (tick_ms % 1000) / 20;
}

int main(void)
{   
    u32 cannle[2]; 
    
    // --- 修复点：将 adcx 变量声明移到这里 ---
    u16 adcx; 

    // 1. 系统初始化
    SystemInit();   
    delay_init();
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
    
    LED_Init();
    BEE_Init();
    LCD_Init();
    LCD_Fill(0,0,LCD_W,LCD_H,BLACK);

    // 2. UI 初始化 (底部栏)
    LCD_Fill(0,219,LCD_W,LCD_H,BLUE); 
    
    // 显示标签：心率、温度、步数、距离
    LCD_ShowChinese(5, 222, "心率", WHITE, BLUE, 16, 0);
    LCD_ShowChinese(85, 222, "温度", WHITE, BLUE, 16, 0);
    LCD_ShowChinese(165, 222, "步数", WHITE, BLUE, 16, 0);
    LCD_ShowChinese(245, 222, "距离", WHITE, BLUE, 16, 0);

    osc_init(&ecg_win,0,0,320,220);     
    ecg_fir_tilter_init();              

    // 3. 传感器初始化
    ADS1292_Init(); 
    Adc_Init();     // LMT70 (PA0)
    IIC_init();     // MPU6050 I2C (PB8, PB9) 
    MPU_Init();     
    
    // ADS1292 启动
    while(Set_ADS1292_Collect(0)) { DS3 =!DS3; }
    
    TIM2_Init(10,7200); 
    EXTI->IMR |= EXTI_Line8; 

    while(1)
    {           
        // --- LED 闪烁 ---
        if(sys_tick - led_tick >= 1000)
        {
            led_tick = sys_tick;
            DS3=!DS3;
        }

        // --- MPU6050 计步 (20ms) ---
        if(sys_tick - mpu_tick >= 20) 
        {
            mpu_tick = sys_tick;
            
            MPU_Get_Accelerometer(&aacx, &aacy, &aacz);
            
            accValue.accX = ((float)aacx / 16384.0f) * 10.0f;
            accValue.accY = ((float)aacy / 16384.0f) * 10.0f;
            accValue.accZ = ((float)aacz / 16384.0f) * 10.0f;
            
            Update_Step_Time(sys_tick);
            
            // 调用简化后的函数
            userSportsInfo = *onSensorChanged(&accValue, &stepTime);
            
            // 刷新显示
            LCD_ShowIntNum(205, 222, userSportsInfo.stepCount, 4, WHITE, BLUE, 16);
            LCD_ShowIntNum(285, 222, (u16)userSportsInfo.distance, 3, WHITE, BLUE, 16);
        }

        // --- LMT70 温度 (500ms) ---
        if(sys_tick - temp_tick >= 500)
        {
            temp_tick = sys_tick;
            
            // --- 修复点：这里只赋值，不声明 ---
            adcx = Get_Adc_Average(ADC_Channel_0, 10); // PA0
            
            current_temp = Calculate_LMT70_Temp(adcx);
            if(current_temp < 0) current_temp = 0; 
            
            sprintf((char*)display_buf, "%.1f", current_temp);
            LCD_ShowString(125, 222, display_buf, WHITE, BLUE, 16, 0);
        }

        // --- ADS1292 心电处理 (不变) ---
        if(ads1292_recive_flag)     
        {
            cannle[0]=ads1292_Cache[3]<<16 | ads1292_Cache[4]<<8 | ads1292_Cache[5];     
            cannle[1]=ads1292_Cache[6]<<16 | ads1292_Cache[7]<<8 | ads1292_Cache[8];
            p_Temp[0] = get_volt(cannle[0]); 
            p_Temp[1] = get_volt(cannle[1]); 
            ecg_sum_temp += p_Temp[1];          
            ecg_sum_count++;                    
            if(ecg_sum_count >= ecg_x_ratio)    
            {
                ecg_avr = ecg_sum_temp/ecg_x_ratio;                 
                if(filter_enable) {
                    ecg_fir_res = (int32_t)ecg_fir_tilter(ecg_avr);     
                    osc_refresh(&ecg_win,ecg_x_value++,ecg_fir_res);    
                } else {
                    osc_refresh(&ecg_win,ecg_x_value++,ecg_avr);    
                }
                ecg_sum_count = 0;  
                ecg_sum_temp = 0;   
                
                LCD_ShowIntNum(45, 222, heart_rate, 3, WHITE, BLUE, 16); 
            }
            ads1292_recive_flag = 0;
        }
    }
}

s32 get_volt(u32 num)
{       
    s32 temp;
    temp = num;
    temp <<= 8;
    temp >>= 8;
    return temp;
}