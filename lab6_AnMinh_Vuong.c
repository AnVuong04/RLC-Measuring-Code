// Lab 6 code/software
// AnMinh Vuong

//-----------------------------------------------------------------------------
// Hardware Target
//-----------------------------------------------------------------------------

// Target Platform: EK-TM4C123GXL Evaluation Board
// Target uC:       TM4C123GH6PM
// System Clock:    40 MHz

// Hardware configuration:

//-------------------------------------------------------------------------------------------------------------
//Device includes, defines, and assembler directives
//-------------------------------------------------------------------------------------------------------------


#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>
#include <inttypes.h>
#include "clock.h"
#include "wait.h"
#include "uart0.h"
#include "tm4c123gh6pm.h"
#include "gpio.h"

// Bit band alias
/*
    PA7 - MEAS_LR

    PB4 - MEAS_C

    PD6 - HIGHSIDE_R

    PA5 - LOWSIDE_R

    PA3 - INTEGRATE

    PC7 - COMP
 */
#define MEAS_LR     (*((volatile uint32_t *)(0x42000000 + (0x400043FC - 0x40000000) * 32 + 7 * 4)))
#define MEAS_C      (*((volatile uint32_t *)(0x42000000 + (0x400053FC - 0x40000000) * 32 + 4 * 4)))
#define HIGHSIDE_R  (*((volatile uint32_t *)(0x42000000 + (0x400073FC - 0x40000000) * 32 + 6 * 4)))
#define LOWSIDE_R   (*((volatile uint32_t *)(0x42000000 + (0x400043FC - 0x40000000) * 32 + 5 * 4)))
#define INTEGRATE   (*((volatile uint32_t *)(0x42000000 + (0x400043FC - 0x40000000) * 32 + 3 * 4)))
#define COMP        (*((volatile uint32_t *)(0x42000000 + (0x400063FC - 0x40000000) * 32 + 7 * 4)))
#define PUSH_BUTTON (*((volatile uint32_t *)(0x42000000 + (0x400253FC - 0x40000000) * 32 + 4 * 4)))

#define MAX_CHARS 80
#define MAX_FIELDS 5

// Port masks
#define MEAS_LR_MASK        128
#define MEAS_C_MASK         16
#define HIGHSIDE_R_MASK     64
#define LOWSIDE_R_MASK      32
#define INTEGRATE_MASK      8
#define COMP_MASK           128
#define PUSH_BUTTON_MASK    16

int time;
int done;

//-------------------------------------------------------------------------------------------------------------
// Subroutines
//-------------------------------------------------------------------------------------------------------------

typedef struct _USER_DATA
{
    char buffer[MAX_CHARS+1];
    uint8_t fieldCount;
    uint8_t fieldPosition[MAX_FIELDS];
    char fieldType[MAX_FIELDS];
} USER_DATA;

// wait for button press
void waitPbPress(void)
{
    while(PUSH_BUTTON);
}

comp()
{
    SYSCTL_RCGCACMP_R |= SYSCTL_RCGCACMP_R0; // Enables clock
    _delay_cycles(3);

    COMP_ACREFCTL_R |= COMP_ACREFCTL_EN;
    COMP_ACREFCTL_R &= ~COMP_ACREFCTL_RNG;
    COMP_ACREFCTL_R |= COMP_ACREFCTL_VREF_M;
    COMP_ACCTL0_R |= COMP_ACCTL0_ASRCP_REF;
    COMP_ACCTL0_R |= COMP_ACCTL0_CINV;
    COMP_ACCTL0_R |= COMP_ACCTL0_ISLVAL;
    waitMicrosecond(10);

    // NVIC Enable
    NVIC_EN0_R |= 1 << (INT_COMP0 - 16);

}


// Initialize Hardware
void initHw()
{
    // Initialize system clock to 40 MHz
    initSystemClockTo40Mhz();

    // Enable the GPIO port that is used for the on-board LED
    SYSCTL_RCGCGPIO_R |= SYSCTL_RCGCGPIO_R0;    // enable Port A GPIO clock
    SYSCTL_RCGCGPIO_R |= SYSCTL_RCGCGPIO_R1;    // enable Port B GPIO clock
    SYSCTL_RCGCGPIO_R |= SYSCTL_RCGCGPIO_R2;    // enable Port C GPIO clock
    SYSCTL_RCGCGPIO_R |= SYSCTL_RCGCGPIO_R3;    // enable Port D GPIO clock
    SYSCTL_RCGCGPIO_R |= SYSCTL_RCGCGPIO_R5;    // enable Port F GPIO clock
    SYSCTL_RCGCTIMER_R |= SYSCTL_RCGCTIMER_R1;  // enable timer 1 clock
    _delay_cycles(3);                           // small delay for the clock to stabilize

    // Configuring
    GPIO_PORTA_DIR_R |= MEAS_LR_MASK | LOWSIDE_R_MASK | INTEGRATE_MASK;
    GPIO_PORTB_DIR_R |= MEAS_C_MASK;
    GPIO_PORTD_DIR_R |= HIGHSIDE_R_MASK;
    GPIO_PORTA_DEN_R |= MEAS_LR_MASK | LOWSIDE_R_MASK | INTEGRATE_MASK;
    GPIO_PORTB_DEN_R |= MEAS_C_MASK;
    selectPinAnalogInput(PORTC, 7);

    GPIO_PORTD_DEN_R |= HIGHSIDE_R_MASK;
    GPIO_PORTF_DIR_R &= ~PUSH_BUTTON_MASK;
    GPIO_PORTF_DEN_R |= PUSH_BUTTON_MASK;
    GPIO_PORTF_PUR_R |= PUSH_BUTTON_MASK;

    // Configure Timer 1 as the time base

    /*
     * Timer:
     * Enable timer
     * Concatenated timer
     * One shot
     * Count up
     * Clear interrupt
     */

    TIMER1_CTL_R &= ~TIMER_CTL_TAEN;                 // turn-off timer before reconfiguring
    TIMER1_CFG_R = TIMER_CFG_32_BIT_TIMER;           // configure as 32-bit timer (A+B)
    TIMER1_TAMR_R = TIMER_TAMR_TAMR_1_SHOT | TIMER_TAMR_TACDIR; // configure for 1 shot, count up
    TIMER1_TAV_R = 0;                                // set to 0

}

// Function that stores the inputed characters
void getsUart0(USER_DATA *data)
{
    int count = 0;
    while (count < MAX_CHARS)
    {
        char c = getcUart0();

        if ((c == 8 || c == 127) && count > 0) //checks for backspace
        {
            count --;
        }
        else if (c == 13 || c == 10 || c == '\n') //checks for enter key
        {
            break;
        }
        else if (c >= 32) //checks for space and printable characters
        {
            data->buffer[count] = c;
            count ++;
        }

    }
    data->buffer[count] = 0;
    return;
}

void parseFields(USER_DATA *data)
{
    data->fieldCount = 0;

    char current;
    char prev = '\0';

    int i = 0;
    for (i = 0; i < MAX_CHARS && data->buffer[i] != '\0' && data->fieldCount < MAX_FIELDS; i ++)
    {
        bool alpha = (data->buffer[i] > 64 && data->buffer[i] < 91) || (data->buffer[i] > 96 && data->buffer[i] < 123);
        bool numeric = data->buffer[i] > 47 && data->buffer[i] < 58;

        current = data->buffer[i];

        if(prev == '\0' && current != '\0')
                {
                    if(alpha)
                    {
                        data->fieldPosition[data->fieldCount] = i;
                        data->fieldType[data->fieldCount] = 'a';
                        data->fieldCount++;
                    }
                    else if(numeric)
                    {
                        data->fieldPosition[data->fieldCount] = i;
                        data->fieldType[data->fieldCount] = 'n';
                        data->fieldCount++;
                    }
                }
                if(!(alpha || numeric))
                {
                    data->buffer[i] = '\0';
                    current = '\0';
                }
                prev = current;
    }
    return;
}

char* getFieldString(USER_DATA* data, uint8_t fieldNumber)
{
    if (fieldNumber <= data->fieldCount)
    {
        return &data->buffer[data->fieldPosition[fieldNumber]];
    }
    else
    {
        return NULL;
    }

}


bool strComp(char strA[], char strB[])
{
    int i;
    for (i = 0; strA[i] != 0; i++)
    {
        if (strA[i] != strB[i])
            return false;
    }
    return true;
}


bool isCommand(USER_DATA* data, const char strCommand[], uint8_t minArguments)
{
    char* firstField = getFieldString(data, 0);
    if(!(strComp(strCommand, firstField)))
    {
        return false;
    }

    if ((data->fieldCount - 1) < minArguments)
    {
        return false;
    }

    return true;
}

void compIsr(void)
{
    TIMER1_CTL_R |= TIMER_CTL_TAEN; // Disable timer

    time = TIMER1_TAV_R;          // Get time

    MEAS_LR = 0;
    LOWSIDE_R = 1;

    COMP_ACMIS_R = COMP_ACMIS_IN0;    // Clear interrupt

    COMP_ACINTEN_R = 0;

    done = 1;

    char buffer[50];
    snprintf(buffer, sizeof(buffer), "%d", time);
    putsUart0("Time in Ticks: ");
    putsUart0(buffer);
    putsUart0("\n");
}

void resistance()
{

    TIMER1_ICR_R = TIMER_ICR_TATOCINT;  // Clear interrupt flag
    COMP_ACINTEN_R = ADC_DCISC_DCINT0;  // Clear interrupt flag

    putsUart0("Measuring resistance \n");

    float r = 0;

    COMP = 1;


    // Discharge capacitor for 1 second
    INTEGRATE = 1;
    HIGHSIDE_R = 0;
    LOWSIDE_R = 1;
    waitMicrosecond(500);

    // Start integration and charge capacitor
    MEAS_LR = 1;
    LOWSIDE_R = 0;

    TIMER1_TAV_R = 0;                // Clears timer
    TIMER1_CTL_R |= TIMER_CTL_TAEN;  // Enable Timer 1A

    COMP_ACINTEN_R |= COMP_ACINTEN_IN0; // Enable interrupt

    while(!done); // Wait for comp interrupt

    TIMER1_CTL_R &= ~TIMER_CTL_TAEN; // Disable Timer 1A

    // Timer is in units of ticks, converting into seconds
    float t = time/(40e6);

    char buffer[50];
    snprintf(buffer, sizeof(buffer), "%.2f", t);
    putsUart0("Time: ");
    putsUart0(buffer);

    // Vc = Vss (1-e^(-t/R * 10^(-6))); solve for R
    r = (t) / (1.379e-6);

    //snprintf
    char ohms[50];
    snprintf(ohms, sizeof(ohms), "%.2f", r);

    putsUart0("\nResistance: ");
    putsUart0(ohms);
    putsUart0(" Ohms\n");


}

void capacitance()
{

    TIMER1_ICR_R = TIMER_ICR_TATOCINT;  // Clear interrupt flag
    COMP_ACINTEN_R = ADC_DCISC_DCINT0;  // Clear interrupt flag

    putsUart0("Measuring capacitance \n");

    float c = 0;

    COMP = 1; // Enable comparator 0

    // Discharge capacitor for 1 second
    MEAS_C = 1;
    MEAS_LR = 0;
    INTEGRATE = 0;
    HIGHSIDE_R = 1;
    LOWSIDE_R = 1;
    waitMicrosecond(500000);

    COMP_ACMIS_R |= COMP_ACMIS_IN0;

    // Start integration and charge capacitor

    TIMER1_TAV_R = 0;                // Clears timer
    TIMER1_CTL_R |= TIMER_CTL_TAEN;  // Enable Timer 1A
    LOWSIDE_R = 0;

    COMP_ACINTEN_R |= COMP_ACINTEN_IN0; // Enable interrupt

    while(!done); // Wait for comp interrupt

    TIMER1_CTL_R &= ~TIMER_CTL_TAEN; // Disable Timer 1A

    // Timer is in units of ticks, converting into seconds
    float t = time/(40e6);

    char buffer[50];
    snprintf(buffer, sizeof(buffer), "%.2f", t);
    putsUart0("Time: ");
    putsUart0(buffer);

    // Vc = Vss (1-e^(-t/R * 10^(-6))); solve for R
    c = (t) / (137904.7953);
    c = c * 1000000;

    //snprintf
    char farads[50];
    snprintf(farads, sizeof(farads), "%.2f", c);

    putsUart0("\nCapacitance: ");
    putsUart0(farads);
    putsUart0(" uFarads\n");


}

void inductance()
{
    TIMER1_ICR_R = TIMER_ICR_TATOCINT;  // Clear interrupt flag
    COMP_ACINTEN_R = 0;  // Clear interrupt flag

    putsUart0("Measuring inductance \n");

    float l = 0;

    // COMP = 1; // Enable comparator 0

    // Discharge capacitor for 1 second
    MEAS_C = 0;
    INTEGRATE = 0;
    LOWSIDE_R = 1;
    waitMicrosecond(500);

    COMP_ACMIS_R |= COMP_ACMIS_IN0;

    // Start integration and charge capacitor
    //
    HIGHSIDE_R = 0;

    //TIMER1_TAV_R = 0;                // Clears timer
    TIMER1_CTL_R |= TIMER_CTL_TAEN;  // Enable Timer 1A
    TIMER1_TAV_R = 0;                // Clears timer

    COMP_ACINTEN_R |= COMP_ACINTEN_IN0; // Enable interrupt

    MEAS_LR = 1;

    while(!done); // Wait for comp interrupt

    TIMER1_CTL_R &= ~TIMER_CTL_TAEN; // Disable Timer 1A

    // Timer is in units of ticks, converting into seconds
    float t = time/(40e6);

    char buffer[50];
    snprintf(buffer, sizeof(buffer), "%.2f", t);
    putsUart0("Time: ");
    putsUart0(buffer);

    // Inductance formula
    l = ((33 * t)/ 1.379) * 1000;
    l = l - .030;


    //snprintf
    char henries[50];
    snprintf(henries, sizeof(henries), "%.4f", l);

    putsUart0("\nInductance: ");
    putsUart0(henries);
    putsUart0(" mHenries\n");
}

//-------------------------------------------------------------------------------------------------------------
// Main
//-------------------------------------------------------------------------------------------------------------


/* 1uH, 10uH, 100uH
0.1uF, 47uF, 100uF
100O, 1kO, 4.7kO
*/

int main()
{
    // Initialize Hardware
    initHw();

    comp();

    initUart0();
    setUart0BaudRate(115200, 40000000);

//    waitMicrosecond(1000000);

    USER_DATA cmd;
    bool valid;

    while(true)
    {

        getsUart0(&cmd);
        parseFields(&cmd);


        COMP = 0;
        MEAS_LR = 0;
        MEAS_C = 0;
        LOWSIDE_R = 0;
        HIGHSIDE_R = 0;
        INTEGRATE = 0;
        done = 0;
        time = 0;


        if(isCommand(&cmd,"r",0)) // Resistance
        {
            resistance();
            valid = true;
        }
        else if(isCommand(&cmd,"c",0)) // Capacitance
        {
            capacitance();
            valid = true;
        }
        else if(isCommand(&cmd,"l",0)) // Inductance
        {
            inductance();
            valid = true;
        }

        if (!valid)
        {
            putsUart0("Invalid command\n");
        }
        valid = false;
    }
}



