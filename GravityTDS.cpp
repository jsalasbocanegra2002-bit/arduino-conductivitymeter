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
CONDUCTImtero - CoSensores (Sensores Comunitarios) 
*****************************************************
Adaptación del codigo de DFRobot Gravity: Analog TDS Sensor/Meter 
https://www.dfrobot.com/wiki/index.php/Gravity:_Analog_TDS_Sensor_/_Meter_For_Arduino_SKU:_SEN0244    
*****************************************************
Este archivo contiene las librerías usadas en el código
*****************************************************/

#include <EEPROM.h>
#include "GravityTDS.h"

#define EEPROM_write(address, p) {int i = 0; byte *pp = (byte*)&(p);for(; i < sizeof(p); i++) EEPROM.write(address+i, pp[i]);}
#define EEPROM_read(address, p)  {int i = 0; byte *pp = (byte*)&(p);for(; i < sizeof(p); i++) pp[i]=EEPROM.read(address+i);}

GravityTDS::GravityTDS()
{
    this->pin = A4;
    this->temperature = 25.0;
    this->aref = 5.0;
    this->adcRange = 1024.0;
    this->kValueAddress = 8;
    this->kValue = 1.0;
}

GravityTDS::~GravityTDS()
{
}

void GravityTDS::setPin(int pin)
{
	this->pin = pin;
}


/***********LECTURA DE TEMPERATURA*******************/
 void GravityTDS::setTemperature(float temp)
{
	this->temperature = (temp-0.503)/0.941;
}

void GravityTDS::setAref(float value)
{
	this->aref = value;
}

void GravityTDS::setAdcRange(float range)
{
      this->adcRange = range;
}

void GravityTDS::setKvalueAddress(int address)
{
      this->kValueAddress = address;
}

void GravityTDS::begin()
{
	pinMode(this->pin,INPUT);
	readKValues();
}

float GravityTDS::getKvalue()
{
	return this->kValue;
}


/*************************CALCULO DE CONDUCTIVIDAD***********************************************/
void GravityTDS::update()
{
/********NECESITAMOS QUE PROMEDIE ACA**************/
  int SCOUNT=500;
  int volt[SCOUNT]; // Defino array con un total de 10 lugares (van a ser 10 mediciones)
  float sum = 0; //  
  float Vaverage = 0; // V Promedio 

  for (int k=0; k<SCOUNT; k++){
    this->analogValue = analogRead(this->pin);
    volt[k]=analogValue; // se supone que esto llena el array con valores que toma el sensor
    sum = sum + volt[k];
 }
 
  Vaverage = sum/SCOUNT; // se supone que acá tengo el voltaje promedio
     
/*******************************************/

  this -> voltage = Vaverage/adcRange*aref;
	this-> ecValue=(689.75*voltage)*kValue;
	this-> ecValue25  =  ecValue / (1.0+0.0179*(temperature-25.0));  //compensacio'n por temperatura
	this-> tdsValue = ecValue25 * TdsFactor;
	if(cmdSerialDataAvailable() > 0)
        {
            ecCalibration(cmdParse());  //si recibe datos cmd por el monitor serial entra al modo calibracio'n
        }
}



float GravityTDS::getVoltageValue()
{
      return voltage;
}

float GravityTDS::getEcValue()
{
      return ecValue;
}

float GravityTDS::getEcValue25()
{
      return ecValue25;
}

void GravityTDS::readKValues()
{
    EEPROM_read(this->kValueAddress, this->kValue);  
    if(EEPROM.read(this->kValueAddress)==0xFF && EEPROM.read(this->kValueAddress+1)==0xFF && EEPROM.read(this->kValueAddress+2)==0xFF && EEPROM.read(this->kValueAddress+3)==0xFF)
    {
      this->kValue = 1.0;   //valor default: k = 1.0
      EEPROM_write(this->kValueAddress, this->kValue);
    }
}

boolean GravityTDS::cmdSerialDataAvailable()
{
  char cmdReceivedChar;
  static unsigned long cmdReceivedTimeOut = millis();
  while (Serial.available()>0) 
  {   
    if (millis() - cmdReceivedTimeOut > 500U) 
    {
      cmdReceivedBufferIndex = 0;
      memset(cmdReceivedBuffer,0,(ReceivedBufferLength+1));
    }
    cmdReceivedTimeOut = millis();
    cmdReceivedChar = Serial.read();
    if (cmdReceivedChar == '\n' || cmdReceivedBufferIndex==ReceivedBufferLength){
		cmdReceivedBufferIndex = 0;
		strupr(cmdReceivedBuffer);
		return true;
    }else{
      cmdReceivedBuffer[cmdReceivedBufferIndex] = cmdReceivedChar;
      cmdReceivedBufferIndex++;
    }
  }
  return false;
}

byte GravityTDS::cmdParse()
{
  byte modeIndex = 0;
  if(strstr(cmdReceivedBuffer, "CALIBRAR") != NULL) //entra al modo calibracio'n
      modeIndex = 1;
  else if(strstr(cmdReceivedBuffer, "SALIR") != NULL) //sale del modo calibracio'n
      modeIndex = 3;
  else if(strstr(cmdReceivedBuffer, "CAL:") != NULL) //"CAL:" debe ir acompañado del valor de conductividad en uS/cm del patro'n
      modeIndex = 2;
  return modeIndex;
}




/************CODIGO DE CALIBRACION***************************/

void GravityTDS::ecCalibration(byte mode)
{
    char *cmdReceivedBufferPtr;
    static boolean ecCalibrationFinish = 0;
    static boolean enterCalibrationFlag = 0;
    float KValueTemp,rawECsolution;
    switch(mode)
    {
      case 0:
      if(enterCalibrationFlag)
         Serial.println(F(">error<"));
      break;
      
      case 1:
      enterCalibrationFlag = 1;
      ecCalibrationFinish = 0;
      //Serial.println();
      Serial.println(F(">calibrando<"));
      //Serial.println(F(">>>Please put the probe into the standard buffer solution<<<"));
      //Serial.println();
      break;
     
      case 2:
      cmdReceivedBufferPtr=strstr(cmdReceivedBuffer, "CAL:");
      cmdReceivedBufferPtr+=strlen("CAL:");
      rawECsolution = strtod(cmdReceivedBufferPtr,NULL);                        //comentar para ingresar valores de patro'n en ppm (tds)
      rawECsolution = rawECsolution*(1.0+0.0179*(temperature-25.0));
      if(enterCalibrationFlag)
      {
  
          KValueTemp = (rawECsolution)/(689.75*voltage);  
          if((rawECsolution>0) && (rawECsolution<2000) && (KValueTemp>0.25) && (KValueTemp<10.0))
          {
              //Serial.println();
              Serial.print(F(">calibrado<"));
              //Serial.print(KValueTemp);
              //Serial.println(F(", Send EXIT to Save and Exit<<<"));
              kValue =  KValueTemp;
              ecCalibrationFinish = 1;
          }
          else{
            //Serial.println();
            Serial.println(F(">fallo<"));
            //Serial.println();
            ecCalibrationFinish = 0;
          }        
      }
      break;

        case 3:
        if(enterCalibrationFlag)
        {
            //Serial.println();
            if(ecCalibrationFinish)
            {
               EEPROM_write(kValueAddress, kValue);
               Serial.print(F(">calibrado"));
            }
            else Serial.print(F(">fallo"));       
            Serial.println(F(",salir<"));
            //Serial.println();
            ecCalibrationFinish = 0;
            enterCalibrationFlag = 0;
        }
        break;
    }
}

