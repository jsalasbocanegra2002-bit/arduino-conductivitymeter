/*
CONDUCTImetro
Copyright (C) 2016 CoSensores

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/


/****************************************************

CONDUCTImetro - CoSensores (Sensores Comunitarios)

https://gitlab.com/cosensores
https://www.facebook.com/cosensores/
https://www.instagram.com/cosensores/

Somos miembros de Universidades Nacionales trabajando junto a comunidades organizadas
en el desarrollo de me'todos para evaluar la presencia de contaminantes
de manera sencilla en el territorio, acompan~ando acciones y procesos reivindicativos.

*****************************************************
Adaptacio'n del codigo de DFRobot Gravity: Analog TDS Sensor/Meter
https://www.dfrobot.com/wiki/index.php/Gravity:_Analog_TDS_Sensor_/_Meter_For_Arduino_SKU:_SEN0244

 1. El codigo fue evaluado en Arduino Uno - IDE 1.0.5
 2. Para calibrar:
     CALIBRAR -> ingresa al modo calibracio'n
     CAL:"valor de conductividad del patro'n" -> se recomienda sc 692 mg/L NaCl = 1413 uS/cm a 25^c
     SALIR -> guarda los parametros y sale del modo de calibracio'n

****************************************************
Librerias control sensor temperatura: ds18b20
https://github.com/PaulStoffregen/OneWire
https://github.com/milesburton/Arduino-Temperature-Control-Library

****************************************************/


/***************************** Definiciones de variables y librerri'as ************************************/
// temperatura
#include <OneWire.h>
#include <DallasTemperature.h>
OneWire ourWire(3);                  // conectar sensor temperatura a pin digital 3
DallasTemperature sensors(&ourWire); // declara una variable u objeto para nuestro sensor

// conductividad
#include <EEPROM.h>
#include "GravityTDS.h"
#define TdsSensorPin A0              // conectar sensor conductividad en pin A0
GravityTDS gravityTds;
#define SCOUNT 10                    // cantidad de muestras para el filtro de mediana
float analogBuffer[SCOUNT];          // buffer de muestras (float para no truncar precisio'n)
int   analogBufferIndex = 0;
bool  bufferFilled = false;          // evita que los ceros iniciales sesguen la mediana

float temperature = 25, tdsValue = 0, kValue = 0, ecValue25 = 0, ecValue = 0, voltage = 0, voltageM = 0;

/***************************** Prototipos ************************************/
float getMedianNum(float bArray[], int iFilterLen);

/***************************** Se recoge informacio'n y se declaran funciones ************************************/

void setup()
{
  Serial.begin(9600); // Le indica al Arduino que inicie comunicacio'n con cualquier dispositivo conectado a los pines RX y TX

  // temperatura
  sensors.begin();    // Se inicia el sensor

  // conductividad
  gravityTds.setPin(TdsSensorPin);
  gravityTds.setAref(5.0);      // voltaje de referencia en ADC, default 5.0V en Arduino UNO
  gravityTds.setAdcRange(1024); // 1024 para 10bit ADC; 4096 para 12bit ADC
  gravityTds.begin();           // Se inicia el sensor
}

/************************************ Co'digo a ejecutar ************************************************/

void loop()
{
  // temperatura
  sensors.requestTemperatures();           // Se envi'a el comando para leer la temperatura
  float temp = sensors.getTempCByIndex(0); // Se obtiene la temperatura en oC
  temperature = (temp - 0.503) / 0.941;    // temperatura corregida

  // conductividad
  kValue = gravityTds.getKvalue();        // valor de calibracio'n
  gravityTds.setTemperature(temperature); // define temperatura para compensacio'n del valor de conductividad
  gravityTds.update();                    // lee y calcula
  voltageM = gravityTds.getVoltageValue();// Llama a la funcion que lee el voltaje
  ecValue  = gravityTds.getEcValue();     // Conductividad sin compensar (a la temperatura medida)

  static unsigned long timepoint = millis();
  if (millis() - timepoint > 3000U) // intervalo de muestreo: 3 s
  {
    timepoint = millis();

    // Guarda la conductividad compensada a 25 oC en el buffer circular
    analogBuffer[analogBufferIndex] = gravityTds.getEcValue25();
    analogBufferIndex++;
    if (analogBufferIndex == SCOUNT)
    {
      analogBufferIndex = 0;
      bufferFilled = true;
    }

    // Calcula la mediana sobre las muestras va'lidas y la guarda en ecValue25
    int validSamples = bufferFilled ? SCOUNT : analogBufferIndex;
    ecValue25 = getMedianNum(analogBuffer, validSamples);
  }

  // Serial.print(voltageM, 3);
  // Serial.println(" v");
  Serial.print(ecValue25, 0);
  Serial.println(" uS/cm");
  // Serial.print(temperature);
  // Serial.println(" ^C");
  // Serial.println(kValue, 3);

  delay(3000);
}


// Filtro de mediana sobre un arreglo de float
float getMedianNum(float bArray[], int iFilterLen)
{
  if (iFilterLen <= 0) return 0;

  float bTab[iFilterLen];
  for (int i = 0; i < iFilterLen; i++)
  {
    bTab[i] = bArray[i];
  }

  float bTemp;
  for (int j = 0; j < iFilterLen - 1; j++)
  {
    for (int i = 0; i < iFilterLen - j - 1; i++)
    {
      if (bTab[i] > bTab[i + 1])
      {
        bTemp        = bTab[i];
        bTab[i]      = bTab[i + 1];
        bTab[i + 1]  = bTemp;
      }
    }
  }

  if ((iFilterLen & 1) > 0)
    bTemp = bTab[(iFilterLen - 1) / 2];
  else
    bTemp = (bTab[iFilterLen / 2] + bTab[iFilterLen / 2 - 1]) / 2.0f;

  return bTemp;
}
