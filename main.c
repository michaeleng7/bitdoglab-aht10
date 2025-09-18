// --- Configuration of I2C Port 1 for BitDogLab ---
//#define I2C_PORT i2c1
//const uint I2C_SDA_PIN = 2;
//const uint I2C_SCL_PIN = 3;

// Include necessary libraries for Raspberry Pi Pico
#include <stdio.h>
#include "pico/stdlib.h"         // Functions for standard I/O and GPIO
#include "hardware/i2c.h"        // Library for I2C communication
#include "aht10.h"               // Library pertaining to the AHT10 sensor
#include "lib/ssd1306.h"         // Library for the SSD1306 OLED display
#include "lib/ssd1306_fonts.h"   // Font definitions for the SSD1306 display

// Configuration for I2C Port 0
#define I2C_PORT i2c0
const uint I2C_SDA_PIN = 0;
const uint I2C_SCL_PIN = 1;

// Define GPIO pins for LEDs and Buzzer
#define LED_BLUE      12
#define LED_RED  13
#define LED_GREEN     11
#define BUZZER        10

// Variable to manage buzzer timing
absolute_time_t next_buzzer_activation;

int main() {
    stdio_init_all(); // Initialize all standard I/O (e.g., USB serial)

    // Initialize I2C port with 100kHz baudrate
    i2c_init(I2C_PORT, 100 * 1000);
    gpio_set_function(I2C_SDA_PIN, GPIO_FUNC_I2C); // Configuration SDA as I2C function
    gpio_set_function(I2C_SCL_PIN, GPIO_FUNC_I2C); // Configuration SCL as I2C function
    gpio_pull_up(I2C_SDA_PIN);  // Activates pull-up necessary on the SDA line
    gpio_pull_up(I2C_SCL_PIN);  // Activates pull-up necessary on the SCL line

    // Initialize GPIO pins for LEDs and Buzzer as output
    gpio_init(LED_BLUE);     gpio_set_dir(LED_BLUE, GPIO_OUT);
    gpio_init(LED_RED); gpio_set_dir(LED_RED, GPIO_OUT);
    gpio_init(LED_GREEN);    gpio_set_dir(LED_GREEN, GPIO_OUT);
    gpio_init(BUZZER);       gpio_set_dir(BUZZER, GPIO_OUT);

    // Initialize AHT10 sensor and check for errors
    if (!aht10_init(I2C_PORT)) {
        printf("Error initializing AHT10 sensor!\n");
        while (1); // Stay here if initialization fails
    }

    // Initialize OLED display
    ssd1306_Init();           // Initialize the display hardware and settings
    ssd1306_Fill(Black);      // Clear the display buffer
    ssd1306_UpdateScreen();   // Update the display with the cleared buffer

    // Define the time for the next buzzer activation
    next_buzzer_activation = get_absolute_time();

    // Main loop to read sensor data and update display
    while (1) {
        aht10_data_t data;  // Struct to hold temperature and humidity data

        // Read data from AHT10 sensor and check for success
        if (aht10_read_data(I2C_PORT, &data)) {
            char buffer[32]; // Buffer for formatted strings

            // === Update OLED display ===
            ssd1306_Fill(Black); // Clear the display buffer
            ssd1306_SetCursor(0, 0);
            ssd1306_WriteString("MONITOR AHT10", Font_7x10, White);

            // Show temperature on display
            snprintf(buffer, sizeof(buffer), "TEMP: %.1f C", data.temperature);
            ssd1306_SetCursor(0, 12);
            ssd1306_WriteString(buffer, Font_7x10, White);

            // Show humidity on display
            snprintf(buffer, sizeof(buffer), "HUMI: %.1f %%", data.humidity);
            ssd1306_SetCursor(0, 24);
            ssd1306_WriteString(buffer, Font_7x10, White);

            // Show alert if conditions are critical
            if (data.humidity > 70.0f || data.temperature < 20.0f) {
                ssd1306_SetCursor(0, 36);
                ssd1306_WriteString("ALERTA: Condicao critica!", Font_6x8, White);
            } else {
                ssd1306_SetCursor(0, 36);
                ssd1306_WriteString("Status: OK", Font_6x8, White);
            }

            ssd1306_UpdateScreen(); // Refresh the display with new data

            // === Log data to serial console ===
            printf("Temperature: %.2f C | Humidity: %.2f %%\n", data.temperature, data.humidity);

            // === Control LEDs based on conditions ===
            bool high_humidity = data.humidity > 70.0f;

            // Blue LED: temperature below 0°C
            gpio_put(LED_BLUE, data.temperature < 0.0f);

            // Red LED: temperature above 35°C or high humidity
            if (!high_humidity && data.temperature >= 35.0f)
                gpio_put(LED_RED, 1);
            else if (!high_humidity)
                gpio_put(LED_RED, 0);

            // Green LED: temperature between 20°C and 30°C
            gpio_put(LED_GREEN, data.temperature >= 20.0f && data.temperature <= 30.0f);

            // === Buzzer alert for high temperature ===
            if (data.temperature >= 40.0f) {
                absolute_time_t agora = get_absolute_time();
                // Check if it's time to activate the buzzer again (10s interval)
                if (absolute_time_diff_us(next_buzzer_activation, agora) <= 0) {
                    gpio_put(BUZZER, 1);
                    sleep_ms(200);       // Buzzer on for 200ms
                    gpio_put(BUZZER, 0);
                    next_buzzer_activation = make_timeout_time_ms(10000); // Next activation in 10 seconds
                }
            }

            // === Blink red LED if humidity is too high ===
            if (high_humidity) {
                for (int i = 0; i < 2; i++) {
                    gpio_put(LED_RED, 1);
                    sleep_ms(500);
                    gpio_put(LED_RED, 0);
                    sleep_ms(500);
                }
                continue; // Skip the 2-second delay at the end of the loop
            }

        } else {
            // Error reading sensor data - log error
            printf("Error reading sensor data!\n");
        }

        sleep_ms(2000); // Wait 2 seconds before the next reading
    }

    return 0; // Program should never reach this point
}