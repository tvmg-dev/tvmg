/*
 * Copyright (c) 2026,  Peter Walton
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * This source code is licensed under the BSD-3-Clause License.
 * See the LICENSE file in the project root for full license text.
 */

#ifndef TVMG_MODBUS_H
#define TVMG_MODBUS_H

#include <Arduino.h>

#define MODBUSTCP_SENSOR_NAME "MODBUSTCP"

class HardwareSerial;
class ModbusRTU;
class ModbusIP;

// Synchronous master facade over modbus-esp8266 (RTU or TCP, never both).
//
// Include this header by its project path. Do not include <ModbusMaster.h>:
// as that may be in the docker build image for the older 4-20ma modbus library.
//
// 0 means success. Coil and discrete results are packed LSB-first into 16-bit
// words, matching the previous getResponseBuffer() layout.
//
// Transaction counters are kept here unless TVMG_MODBUS_LIB_STATS is defined.
// Do not define that macro until modbus-esp8266 is patched and the docker image
// is rebuilt. The unpatched 4.1.0 library has no getTransactionCounts().

class ModbusMaster
{
public:
   static const uint8_t MB_SUCCESS = 0;
   static const uint8_t MB_FAILURE = 0xE1;
   static const uint8_t MB_TIMEOUT = 0xE4;

   static const uint16_t MAX_WORDS = 64;
   static const uint16_t MAX_BITS  = 256;

   ModbusMaster();
   ~ModbusMaster();

   bool beginRtu( HardwareSerial *serial,int16_t txPin );
   bool beginTcp();
   bool isOk() const;

   uint8_t readCoils( uint8_t slaveId,uint16_t address,uint16_t count );
   uint8_t readDiscreteInputs( uint8_t slaveId,uint16_t address,uint16_t count );
   uint8_t readHoldingRegisters( uint8_t slaveId,uint16_t address,uint16_t count );
   uint8_t readInputRegisters( uint8_t slaveId,uint16_t address,uint16_t count );

   uint16_t getResponseBuffer( uint8_t index ) const;
   void     clearResponseBuffer();
   void     getTransactionCounts( uint32_t *total,uint32_t *failed ) const;
   void     completeTransaction( uint8_t status );

private:
   enum Kind {
      KIND_NONE,
      KIND_RTU,
      KIND_TCP
   };

   uint8_t readWords( uint8_t slaveId,uint16_t address,uint16_t count,bool holding );
   uint8_t readBits( uint8_t slaveId,uint16_t address,uint16_t count,bool coils );
   uint8_t waitFor( uint16_t transactionId );
   bool    ensureTcp();
   void    noteTransaction( bool ok );
   void    packBits( const bool *bits,uint16_t count );

   Kind           m_kind;
   bool           m_ok;
   ModbusRTU     *m_rtu;
   ModbusIP      *m_ip;
   IPAddress      m_tcpAddress;
   uint16_t       m_tcpPort;
   uint16_t       m_requestDelay;
   uint32_t       m_lastTcpActivity;
   uint16_t       m_response[ MAX_WORDS ];
   uint8_t        m_lastStatus;
   bool           m_transactionDone;
   uint32_t       m_total;
   uint32_t       m_failed;
};

#endif
