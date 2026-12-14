.. zephyr:code-sample:: blinky
   :name: Blinky
   :relevant-api: gpio_interface

   Blink an LED forever using the GPIO API.

Overview
********

The Blinky sample blinks an LED forever using the :ref:`GPIO API <gpio_api>`.

The source code shows how to:

#. Get a pin specification from the :ref:`devicetree <dt-guide>` as a
   :c:struct:`gpio_dt_spec`
#. Configure the GPIO pin as an output
#. Toggle the pin forever

See :zephyr:code-sample:`pwm-blinky` for a similar sample that uses the PWM API instead.

.. _blinky-sample-requirements:

Requirements
************

Your board must:

#. Have an LED connected via a GPIO pin (these are called "User LEDs" on many of
   Zephyr's :ref:`boards`).
#. Have the LED configured using the ``led0`` devicetree alias.

SSD1306 OLED
************

For the nRF5340 DK, connect a 128x64 I2C SSD1306 module as follows:

* VCC to 3V3
* GND to GND
* SDA to Arduino SDA (P1.02)
* SCL to Arduino SCL (P1.03)

The board overlay configures the display at I2C address ``0x3c``. The OLED
shows sensor readings and the LED state.

BME280 sensor
*************

Connect the BME280 module to the same I2C pins:

* VCC to 3V3
* GND to GND
* SDA to Arduino SDA (P1.02)
* SCL to Arduino SCL (P1.03)

The overlay configures the sensor at I2C address ``0x76``. If the module's
SDO pin is set for address ``0x77``, change the sensor node's ``reg`` value in
the overlay to ``<0x77>``. Zephyr's built-in BME280 sensor driver is used; the
external Bosch SensorAPI library is not needed.

SD card
*******

Connect a 3.3 V-compatible SPI SD-card module to the nRF5340 DK Arduino
header:

* CS to D10 (P1.12)
* MOSI to D11 (P1.13)
* MISO to D12 (P1.14)
* SCK to D13 (P1.15)
* VCC to 3V3 and GND to GND

The card must be formatted as FAT32. The application mounts it at ``/SD:`` and
creates a new indexed CSV file (``LOG00001.CSV``, ``LOG00002.CSV``, etc.) on
each boot. It appends one sample per minute. The CSV contains temperature in
Celsius and pressure in kPa; humidity in percent is included when the sensor
supports that channel. The display shows the number of records written to the
current file. The card is not formatted by the application.

Building and Running
********************

Build and flash for the nRF5340 DK as follows:

.. zephyr-app-commands::
   :zephyr-app: .
   :board: nrf5340dk/nrf5340/cpuapp
   :goals: build flash
   :compact:

After flashing, the LED blinks and the OLED updates temperature, humidity,
pressure, and the current file's record count once per second. Sensor readings
are appended to the SD-card CSV file once per minute.

Build errors
************

You will see a build error at the source code line defining the ``struct
gpio_dt_spec led`` variable if you try to build Blinky for an unsupported
board.

On GCC-based toolchains, the error looks like this:

.. code-block:: none

   error: '__device_dts_ord_DT_N_ALIAS_led_P_gpios_IDX_0_PH_ORD' undeclared here (not in a function)

Adding board support
********************

To add support for your board, add something like this to your devicetree:

.. code-block:: DTS

   / {
   	aliases {
   		led0 = &myled0;
   	};

   	leds {
   		compatible = "gpio-leds";
   		myled0: led_0 {
   			gpios = <&gpio0 13 GPIO_ACTIVE_LOW>;
                };
   	};
   };

The above sets your board's ``led0`` alias to use pin 13 on GPIO controller
``gpio0``. The pin flags :c:macro:`GPIO_ACTIVE_LOW` mean the LED is on when
the pin is set to its low state, and off when the pin is in its high state.

Tips:

- See :dtcompatible:`gpio-leds` for more information on defining GPIO-based LEDs
  in devicetree.

- If you're not sure what to do, check the devicetrees for supported boards which
  use the same SoC as your target. See :ref:`get-devicetree-outputs` for details.

- See :zephyr_file:`include/zephyr/dt-bindings/gpio/gpio.h` for the flags you can use
  in devicetree.

- If the LED is built in to your board hardware, the alias should be defined in
  your :ref:`BOARD.dts file <devicetree-in-out-files>`. Otherwise, you can
  define one in a :ref:`devicetree overlay <set-devicetree-overlays>`.
