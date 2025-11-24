#include "adc.h"
#include "delay.h"

// 硬件引脚定义 (如果你的硬件接在 PA4/PA2，请修改这里)
#define LMT70_ADC_GPIO_PORT    GPIOA
#define LMT70_ADC_GPIO_PIN     GPIO_Pin_0    // 模拟输入引脚 PA0
#define LMT70_ADC_CHANNEL      ADC_Channel_0 // 对应 ADC 通道 0

#define LMT70_CTRL_GPIO_PORT   GPIOA
#define LMT70_CTRL_GPIO_PIN    GPIO_Pin_1    // 控制引脚 PA1 (T_ON)

// 初始化 ADC 和 LMT70 控制引脚
void Adc_Init(void)
{ 	
    ADC_InitTypeDef ADC_InitStructure; 
    GPIO_InitTypeDef GPIO_InitStructure;

    // 1. 开启时钟 (GPIOA 和 ADC1)
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_ADC1, ENABLE );	  
    RCC_ADCCLKConfig(RCC_PCLK2_Div6);   // 72M/6=12MHz, ADC时钟不能超过14M

    // 2. 配置 ADC 模拟输入引脚 (PA0)
    GPIO_InitStructure.GPIO_Pin = LMT70_ADC_GPIO_PIN;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AIN; 
    GPIO_Init(LMT70_ADC_GPIO_PORT, &GPIO_InitStructure);	

    // 3. 配置 LMT70 控制引脚 (PA1) - 推挽输出
    GPIO_InitStructure.GPIO_Pin = LMT70_CTRL_GPIO_PIN;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP; 
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(LMT70_CTRL_GPIO_PORT, &GPIO_InitStructure);
    
    // 默认开启 LMT70 (拉高 T_ON)
    GPIO_SetBits(LMT70_CTRL_GPIO_PORT, LMT70_CTRL_GPIO_PIN);

    // 4. ADC 参数配置
    ADC_DeInit(ADC1);  
    ADC_InitStructure.ADC_Mode = ADC_Mode_Independent;  // 独立模式
    ADC_InitStructure.ADC_ScanConvMode = DISABLE;       // 单通道模式 (非扫描)
    ADC_InitStructure.ADC_ContinuousConvMode = DISABLE; // 单次转换 (非连续)
    ADC_InitStructure.ADC_ExternalTrigConv = ADC_ExternalTrigConv_None; // 软件触发
    ADC_InitStructure.ADC_DataAlign = ADC_DataAlign_Right; // 右对齐
    ADC_InitStructure.ADC_NbrOfChannel = 1;             // 1个通道
    ADC_Init(ADC1, &ADC_InitStructure);	  
  
    ADC_Cmd(ADC1, ENABLE); // 使能 ADC1
    
    // 5. ADC 校准
    ADC_ResetCalibration(ADC1);	 
    while(ADC_GetResetCalibrationStatus(ADC1));	
    ADC_StartCalibration(ADC1);	 
    while(ADC_GetCalibrationStatus(ADC1));	 
}				  

// 读取一次 ADC 值
u16 Get_Adc(u8 ch)   
{
    // 设置指定 ADC 的规则组通道
    ADC_RegularChannelConfig(ADC1, ch, 1, ADC_SampleTime_239Cycles5 );	  			    
    
    ADC_SoftwareStartConvCmd(ADC1, ENABLE);		// 启动转换
    
    while(!ADC_GetFlagStatus(ADC1, ADC_FLAG_EOC ));// 等待转换结束

    return ADC_GetConversionValue(ADC1);	// 返回结果
}

// 读取多次取平均值 (这是 main.c 中调用的核心函数)
u16 Get_Adc_Average(u8 ch, u8 times)
{
    u32 temp_val = 0;
    u8 t;
    for(t = 0; t < times; t++)
    {
        temp_val += Get_Adc(ch);
        delay_ms(5);
    }
    return temp_val / times;
}