#include <assert.h>
#include "main.h"
#include "gpio.h"

GPIO_TypeDef test_gpioa, test_gpiob, test_gpioc, test_gpiod;
static uint16_t driven, high, outputs, inputs;

void Test_EnableGpioClock(GPIO_TypeDef* port) { (void)port; }

void HAL_GPIO_WritePin(GPIO_TypeDef* port, uint16_t pin, GPIO_PinState state)
{
    if (port != GPIOA) return;
    assert(!(pin & driven));
    driven |= pin;
    if (state == GPIO_PIN_SET) high |= pin;
}

void HAL_GPIO_Init(GPIO_TypeDef* port, GPIO_InitTypeDef* config)
{
    if (port == GPIOC) assert(!(config->Pin & 0x0fU));
    if (port != GPIOA) return;
    if (config->Mode == GPIO_MODE_INPUT) inputs |= config->Pin;
    else {
        assert(config->Mode == GPIO_MODE_OUTPUT_PP && !(config->Pin & ~driven));
        outputs |= config->Pin;
    }
}

int main(void)
{
    MX_GPIO_Init();
    assert(outputs == (GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2) && driven == outputs);
    assert(high == GPIO_PIN_2);
    assert(inputs == (GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7 | EC_MAIN_RI_Pin));
    return 0;
}
