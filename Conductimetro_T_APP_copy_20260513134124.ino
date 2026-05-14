/*
CONDUCTImetro - CoSensores
Versio'n con ecuacio'n EC personalizada:
    ec(V) = 447.8 * V^2 + 227.6 * V + 15.3

Imprime en cada ciclo:
    - Temperatura medida (oC)
    - EC calculada por la librer'i'a GravityTDS (compensada a 25 oC)
    - EC calculada por la ecuacio'n personalizada  (compensada a 25 oC)

GPL v3 - ver cabecera original.
*/


/***************************** Librer'i'as ************************************/
// temperatura
#include <OneWire.h>
#include <DallasTemperature.h>
OneWire ourWire(3);                  // sensor de temperatura en pin digital 3
DallasTemperature sensors(&ourWire);

// conductividad
#include <EEPROM.h>
#include "GravityTDS.h"
#define TdsSensorPin A0
GravityTDS gravityTds;

/***************************** Buffers y variables ************************************/
#define SCOUNT 10                       // muestras del filtro de mediana

float bufferLib[SCOUNT];                // EC compensada a 25oC - librer'i'a
float bufferCustom[SCOUNT];             // EC compensada a 25oC - ecuacio'n propia
int   bufferIndex   = 0;
bool  bufferFilled  = false;

float temperature   = 25;
float voltageM      = 0;
float ecLib         = 0;                // EC sin compensar - librer'i'a
float ecLib25       = 0;                // EC@25oC mediana - librer'i'a
float ecCustom25    = 0;                // EC@25oC mediana - ecuacio'n propia

/***************************** Prototipos ************************************/
float getMedianNum(float bArray[], int iFilterLen);
float customEC(float V);                // ecuacio'n personalizada (V -> uS/cm)
float compensate25(float ec, float tC); // compensacio'n a 25 oC

/***************************** setup ************************************/
void setup()
{
  Serial.begin(9600);

  sensors.begin();

  gravityTds.setPin(TdsSensorPin);
  gravityTds.setAref(5.0);
  gravityTds.setAdcRange(1024);
  gravityTds.begin();
}

/***************************** loop ************************************/
void loop()
{
  // ---------- temperatura ----------
  sensors.requestTemperatures();
  float temp  = sensors.getTempCByIndex(0);

  // Si el sensor esta' desconectado o devuelve un valor absurdo,
  // usar 25 oC como fallback y avisar.
  bool tempOk = true;
  if (temp == DEVICE_DISCONNECTED_C || temp < -50.0f || temp > 100.0f) {
    temperature = 25.0f;
    tempOk = false;
  } else {
    temperature = (temp - 0.503f) / 0.941f;   // correccio'n existente
  }

  // ---------- conductividad ----------
  gravityTds.setTemperature(temperature);
  gravityTds.update();                      // lee ADC, filtra, atiende CAL/SALIR

  voltageM = gravityTds.getVoltageValue();  // voltaje filtrado de la sonda
  ecLib    = gravityTds.getEcValue();       // EC librer'i'a (sin compensar)

  // EC con la ecuacio'n personalizada (sin compensar)
  float ecCustomRaw = customEC(voltageM);

  // Compensacio'n a 25 oC para ambas
  float ecLib25_inst    = compensate25(ecLib,        temperature);
  float ecCustom25_inst = compensate25(ecCustomRaw,  temperature);

  // ---------- muestreo cada 3 s ----------
  static unsigned long timepoint = millis();
  if (millis() - timepoint > 3000U)
  {
    timepoint = millis();

    bufferLib[bufferIndex]    = ecLib25_inst;
    bufferCustom[bufferIndex] = ecCustom25_inst;
    bufferIndex++;
    if (bufferIndex == SCOUNT)
    {
      bufferIndex  = 0;
      bufferFilled = true;
    }

    int validSamples = bufferFilled ? SCOUNT : bufferIndex;
    ecLib25      = getMedianNum(bufferLib,    validSamples);
    ecCustom25   = getMedianNum(bufferCustom, validSamples);
  }

  // ---------- salida por serie ----------
  // Formato compatible con Serial Plotter de Arduino IDE:
  //   T:<oC>  V:<volt>  Lib:<uS/cm>  Nueva:<uS/cm>
  Serial.print("T:");
  Serial.print(temperature, 2);
  Serial.print("  V:");
  Serial.print(voltageM, 3);
  Serial.print("  Lib:");
  Serial.print(ecLib25, 1);
  Serial.print("  Nueva:");
  Serial.print(ecCustom25, 1);
  Serial.print(" uS/cm");
  if (!tempOk) {
    Serial.print("  [WARN: temp sensor desconectado, usando 25oC]");
  }
  Serial.println();

  delay(3000);
}

/***************************** funciones ************************************/

// Ecuacio'n personalizada: ec(V) = 447.8*V^2 + 227.6*V + 15.3
float customEC(float V)
{
  return 447.8f * V * V + 227.6f * V + 15.3f;
}

// Compensacio'n esta'ndar a 25 oC (coef. ~2 %/oC para soluciones acuosas diluidas)
float compensate25(float ec, float tC)
{
  return ec / (1.0f + 0.02f * (tC - 25.0f));
}

// Filtro de mediana sobre arreglo float
float getMedianNum(float bArray[], int iFilterLen)
{
  if (iFilterLen <= 0) return 0;

  float bTab[iFilterLen];
  for (int i = 0; i < iFilterLen; i++) bTab[i] = bArray[i];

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
    return bTab[(iFilterLen - 1) / 2];
  else
    return (bTab[iFilterLen / 2] + bTab[iFilterLen / 2 - 1]) / 2.0f;
}
