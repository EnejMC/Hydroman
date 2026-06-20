################################################################################
# Automatically-generated file. Do not edit!
# Toolchain: GNU Tools for STM32 (13.3.rel1)
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../Sistem/DCDC.c \
../Sistem/bq25756e.c \
../Sistem/bq25756e_platform_i2c.c \
../Sistem/timing_utils.c 

OBJS += \
./Sistem/DCDC.o \
./Sistem/bq25756e.o \
./Sistem/bq25756e_platform_i2c.o \
./Sistem/timing_utils.o 

C_DEPS += \
./Sistem/DCDC.d \
./Sistem/bq25756e.d \
./Sistem/bq25756e_platform_i2c.d \
./Sistem/timing_utils.d 


# Each subdirectory must supply rules for building sources it contributes
Sistem/%.o Sistem/%.su Sistem/%.cyclo: ../Sistem/%.c Sistem/subdir.mk
	arm-none-eabi-gcc "$<" -mcpu=cortex-m4 -std=gnu11 -g3 -DDEBUG -DUSE_HAL_DRIVER -DSTM32G483xx -c -I../Core/Inc -I../Drivers/STM32G4xx_HAL_Driver/Inc -I../Drivers/STM32G4xx_HAL_Driver/Inc/Legacy -I../Drivers/CMSIS/Device/ST/STM32G4xx/Include -I../Drivers/CMSIS/Include -I"/home/uporabnik/Documents/ULFE/Hydroman/CubeIDE/DCDC_na_BMS_kontroler/Sistem/Include" -O0 -ffunction-sections -fdata-sections -Wall -fstack-usage -fcyclomatic-complexity -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" --specs=nano.specs -mfpu=fpv4-sp-d16 -mfloat-abi=hard -mthumb -o "$@"

clean: clean-Sistem

clean-Sistem:
	-$(RM) ./Sistem/DCDC.cyclo ./Sistem/DCDC.d ./Sistem/DCDC.o ./Sistem/DCDC.su ./Sistem/bq25756e.cyclo ./Sistem/bq25756e.d ./Sistem/bq25756e.o ./Sistem/bq25756e.su ./Sistem/bq25756e_platform_i2c.cyclo ./Sistem/bq25756e_platform_i2c.d ./Sistem/bq25756e_platform_i2c.o ./Sistem/bq25756e_platform_i2c.su ./Sistem/timing_utils.cyclo ./Sistem/timing_utils.d ./Sistem/timing_utils.o ./Sistem/timing_utils.su

.PHONY: clean-Sistem

