#include "inputs.h"



uint8_t Key1_read(void)
{
    if(HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_9))
    	return 1;

    return 0 ;
}

uint8_t Key2_read(void)
{
	if(HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_7))
	    	return 1;

	    return 0 ;
}
