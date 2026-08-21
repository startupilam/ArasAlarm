################################################################################
# Automatically-generated file. Do not edit!
# Toolchain: GNU Tools for STM32 (13.3.rel1)
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../Core/Src/alarms.c \
../Core/Src/battery.c \
../Core/Src/ds1307.c \
../Core/Src/ds18b20.c \
../Core/Src/freertos.c \
../Core/Src/inputs.c \
../Core/Src/main.c \
../Core/Src/memory.c \
../Core/Src/mq.c \
../Core/Src/outputs.c \
../Core/Src/sim800.c \
../Core/Src/smslist.c \
../Core/Src/stm32f1xx_hal_msp.c \
../Core/Src/stm32f1xx_it.c \
../Core/Src/syscalls.c \
../Core/Src/sysmem.c \
../Core/Src/system_stm32f1xx.c \
../Core/Src/ws2812.c \
../Core/Src/zones.c 

OBJS += \
./Core/Src/alarms.o \
./Core/Src/battery.o \
./Core/Src/ds1307.o \
./Core/Src/ds18b20.o \
./Core/Src/freertos.o \
./Core/Src/inputs.o \
./Core/Src/main.o \
./Core/Src/memory.o \
./Core/Src/mq.o \
./Core/Src/outputs.o \
./Core/Src/sim800.o \
./Core/Src/smslist.o \
./Core/Src/stm32f1xx_hal_msp.o \
./Core/Src/stm32f1xx_it.o \
./Core/Src/syscalls.o \
./Core/Src/sysmem.o \
./Core/Src/system_stm32f1xx.o \
./Core/Src/ws2812.o \
./Core/Src/zones.o 

C_DEPS += \
./Core/Src/alarms.d \
./Core/Src/battery.d \
./Core/Src/ds1307.d \
./Core/Src/ds18b20.d \
./Core/Src/freertos.d \
./Core/Src/inputs.d \
./Core/Src/main.d \
./Core/Src/memory.d \
./Core/Src/mq.d \
./Core/Src/outputs.d \
./Core/Src/sim800.d \
./Core/Src/smslist.d \
./Core/Src/stm32f1xx_hal_msp.d \
./Core/Src/stm32f1xx_it.d \
./Core/Src/syscalls.d \
./Core/Src/sysmem.d \
./Core/Src/system_stm32f1xx.d \
./Core/Src/ws2812.d \
./Core/Src/zones.d 


# Each subdirectory must supply rules for building sources it contributes
Core/Src/%.o Core/Src/%.su Core/Src/%.cyclo: ../Core/Src/%.c Core/Src/subdir.mk
	arm-none-eabi-gcc "$<" -mcpu=cortex-m3 -std=gnu11 -g3 -DDEBUG -DUSE_HAL_DRIVER -DSTM32F103xE -c -I../Core/Inc -I../Drivers/STM32F1xx_HAL_Driver/Inc -I../Drivers/STM32F1xx_HAL_Driver/Inc/Legacy -I../Drivers/CMSIS/Device/ST/STM32F1xx/Include -I../Drivers/CMSIS/Include -I../Middlewares/Third_Party/FreeRTOS/Source/include -I../Middlewares/Third_Party/FreeRTOS/Source/CMSIS_RTOS_V2 -I../Middlewares/Third_Party/FreeRTOS/Source/portable/GCC/ARM_CM3 -O0 -ffunction-sections -fdata-sections -Wall -fstack-usage -fcyclomatic-complexity -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" --specs=nano.specs -mfloat-abi=soft -mthumb -o "$@"

clean: clean-Core-2f-Src

clean-Core-2f-Src:
	-$(RM) ./Core/Src/alarms.cyclo ./Core/Src/alarms.d ./Core/Src/alarms.o ./Core/Src/alarms.su ./Core/Src/battery.cyclo ./Core/Src/battery.d ./Core/Src/battery.o ./Core/Src/battery.su ./Core/Src/ds1307.cyclo ./Core/Src/ds1307.d ./Core/Src/ds1307.o ./Core/Src/ds1307.su ./Core/Src/ds18b20.cyclo ./Core/Src/ds18b20.d ./Core/Src/ds18b20.o ./Core/Src/ds18b20.su ./Core/Src/freertos.cyclo ./Core/Src/freertos.d ./Core/Src/freertos.o ./Core/Src/freertos.su ./Core/Src/inputs.cyclo ./Core/Src/inputs.d ./Core/Src/inputs.o ./Core/Src/inputs.su ./Core/Src/main.cyclo ./Core/Src/main.d ./Core/Src/main.o ./Core/Src/main.su ./Core/Src/memory.cyclo ./Core/Src/memory.d ./Core/Src/memory.o ./Core/Src/memory.su ./Core/Src/mq.cyclo ./Core/Src/mq.d ./Core/Src/mq.o ./Core/Src/mq.su ./Core/Src/outputs.cyclo ./Core/Src/outputs.d ./Core/Src/outputs.o ./Core/Src/outputs.su ./Core/Src/sim800.cyclo ./Core/Src/sim800.d ./Core/Src/sim800.o ./Core/Src/sim800.su ./Core/Src/smslist.cyclo ./Core/Src/smslist.d ./Core/Src/smslist.o ./Core/Src/smslist.su ./Core/Src/stm32f1xx_hal_msp.cyclo ./Core/Src/stm32f1xx_hal_msp.d ./Core/Src/stm32f1xx_hal_msp.o ./Core/Src/stm32f1xx_hal_msp.su ./Core/Src/stm32f1xx_it.cyclo ./Core/Src/stm32f1xx_it.d ./Core/Src/stm32f1xx_it.o ./Core/Src/stm32f1xx_it.su ./Core/Src/syscalls.cyclo ./Core/Src/syscalls.d ./Core/Src/syscalls.o ./Core/Src/syscalls.su ./Core/Src/sysmem.cyclo ./Core/Src/sysmem.d ./Core/Src/sysmem.o ./Core/Src/sysmem.su ./Core/Src/system_stm32f1xx.cyclo ./Core/Src/system_stm32f1xx.d ./Core/Src/system_stm32f1xx.o ./Core/Src/system_stm32f1xx.su ./Core/Src/ws2812.cyclo ./Core/Src/ws2812.d ./Core/Src/ws2812.o ./Core/Src/ws2812.su ./Core/Src/zones.cyclo ./Core/Src/zones.d ./Core/Src/zones.o ./Core/Src/zones.su

.PHONY: clean-Core-2f-Src

