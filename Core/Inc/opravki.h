/*
 * opravki.h
 *
 *  Created on: Dec 23, 2026
 *      Author: uporabnik
 */

#ifndef INC_OPRAVKI_H_
#define INC_OPRAVKI_H_

#include "bq25756e.h"
#include "stm32g4xx_hal.h"

//funkcije
bq25756e_r DCDC_task(bq25756e_w *write);
uint8_t DCDC_kurbl(I2C_HandleTypeDef *hi2c);

#endif /* INC_OPRAVKI_H_ */
