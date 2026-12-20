/*
 * Copyright (c) 2026,  Peter Walton
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * This source code is licensed under the BSD-3-Clause License.
 * See the LICENSE file in the project root for full license text.
 */

#include <ModbusRTU.h>
#include <ModbusIP_ESP8266.h>

#include <cJSON.h>

#include "src/config/Config.h"
#include "src/network/ModbusMaster.h"

#define MODBUS_TCP_DEFAULT_PORT 500
#define MODBUS_TCP_DEFAULT_DELAY 10
#define TCP_IDLE_CLOSE_MS        40000
#define TCP_CONNECT_WAIT_MS      2000
#define TRANSACTION_WAIT_MS      2500

// Library timeouts (MODBUSRTU_TIMEOUT / MODBUSIP_TIMEOUT) are 1000 ms and are
// not overridable from build_opt.h without patching modbus-esp8266.

static ModbusMaster *s_active = nullptr;

static bool onTransaction( Modbus::ResultCode event,uint16_t transactionId,void *data )
{
   (void) transactionId;
   (void) data;

   if ( s_active )
   {
      s_active->completeTransaction( static_cast<uint8_t>( event ) );
   }

   return true;
}

ModbusMaster::ModbusMaster() :
   m_kind( KIND_NONE ),
   m_ok( false ),
   m_rtu( nullptr ),
   m_ip( nullptr ),
   m_tcpAddress(),
   m_tcpPort( MODBUS_TCP_DEFAULT_PORT ),
   m_requestDelay( MODBUS_TCP_DEFAULT_DELAY ),
   m_lastTcpActivity( 0 ),
   m_response(),
   m_lastStatus( MB_FAILURE ),
   m_transactionDone( false ),
   m_total( 0 ),
   m_failed( 0 )
{
   clearResponseBuffer();
}

ModbusMaster::~ModbusMaster()
{
   delete m_rtu;
   delete m_ip;
}

bool ModbusMaster::beginRtu( HardwareSerial *serial,int16_t txPin )
{
   if ( !serial || m_kind != KIND_NONE )
   {
      return false;
   }

   m_rtu = new ModbusRTU();
   if ( !m_rtu )
   {
      return false;
   }

   m_rtu->begin( serial,txPin );
   m_rtu->master();
   m_kind = KIND_RTU;
   m_ok = true;

   TVMG_MSG( "Modbus RTU master ready, DE pin %d",txPin );
   return true;
}

bool ModbusMaster::beginTcp()
{
   if ( m_kind != KIND_NONE )
   {
      return false;
   }

   cJSON *root = getAllSensorJSON();

   if ( !root || !isSensorRequired( MODBUSTCP_SENSOR_NAME ) )
   {
      TVMG_WARN( "Failed to register ModbusTCP" );
      return false;
   }

   cJSON *sensor;
   cJSON_ArrayForEach( sensor,root )
   {
      if ( strcmpcJSON( sensor,"type",MODBUSTCP_SENSOR_NAME ) != 0 )
      {
         continue;
      }

      String name = getStringFromcJSON( sensor,"name" );
      uint8_t id = getIntFromcJSON( sensor,"id",1 );

      setSensorName( MODBUSTCP,id,name );

      if ( !m_tcpAddress.fromString( getStringFromcJSON( sensor,"tcpServerAddress" ) ) )
      {
         TVMG_ERROR( "Failed to convert TCP server IP address" );
         return false;
      }

      m_tcpPort = getIntFromcJSON( sensor,"tcpServerPort",MODBUS_TCP_DEFAULT_PORT );
      m_requestDelay = getIntFromcJSON( sensor,"tcpServerDelay",MODBUS_TCP_DEFAULT_DELAY );

      TVMG_MSG( "ModbusTCP : name %s, Server : %s, port %u",name.c_str(),
                        m_tcpAddress.toString().c_str(),m_tcpPort );
      break;
   }

   if ( m_tcpAddress == IPAddress( 0,0,0,0 ) )
   {
      TVMG_WARN( "Failed to register ModbusTCP" );
      return false;
   }

   m_ip = new ModbusIP();
   if ( !m_ip )
   {
      return false;
   }

   m_ip->client();
   m_kind = KIND_TCP;
   m_ok = true;

   TVMG_MSG( "Registered ModbusTCP" );
   return true;
}

bool ModbusMaster::isOk() const
{
   return m_ok;
}

void ModbusMaster::completeTransaction( uint8_t status )
{
   m_lastStatus = status;
   m_transactionDone = true;
}

void ModbusMaster::clearResponseBuffer()
{
   memset( m_response,0,sizeof( m_response ) );
}

uint16_t ModbusMaster::getResponseBuffer( uint8_t index ) const
{
   if ( index >= MAX_WORDS )
   {
      return 0;
   }

   return m_response[ index ];
}

void ModbusMaster::getTransactionCounts( uint32_t *total,uint32_t *failed ) const
{
#if defined(TVMG_MODBUS_LIB_STATS)
   // Stage 2 only. modbus-esp8266 4.1.0 does not provide this symbol.
   if ( m_rtu )
   {
      m_rtu->getTransactionCounts( total,failed );
   }
   else if ( m_ip )
   {
      m_ip->getTransactionCounts( total,failed );
   }
   else
   {
      if ( total )  { *total = 0; }
      if ( failed ) { *failed = 0; }
   }
#else
   if ( total )
   {
      *total = m_total;
   }

   if ( failed )
   {
      *failed = m_failed;
   }
#endif
}

void ModbusMaster::noteTransaction( bool ok )
{
#if !defined(TVMG_MODBUS_LIB_STATS)
   m_total++;
   if ( !ok )
   {
      m_failed++;
   }
#else
   (void) ok;
#endif
}

void ModbusMaster::packBits( const bool *bits,uint16_t count )
{
   clearResponseBuffer();

   for ( uint16_t i = 0; i < count; i++ )
   {
      if ( bits[ i ] )
      {
         m_response[ i / 16 ] |= ( 1u << ( i % 16 ) );
      }
   }
}

bool ModbusMaster::ensureTcp()
{
   if ( !m_ip )
   {
      return false;
   }

   if ( m_lastTcpActivity && ( millis() - m_lastTcpActivity > TCP_IDLE_CLOSE_MS ) && m_ip->isConnected( m_tcpAddress ) )
   {
      TVMG_DEBUG( "ModbusTCP: closing idle connection" );
      m_ip->disconnect( m_tcpAddress );
   }

   if ( m_ip->isConnected( m_tcpAddress ) )
   {
      return true;
   }

   if ( !m_ip->connect( m_tcpAddress,m_tcpPort ) )
   {
      TVMG_ERROR( "Failed to connect to ModbusTCP server" );
      return false;
   }

   uint32_t start = millis();
   while ( !m_ip->isConnected( m_tcpAddress ) && ( millis() - start < TCP_CONNECT_WAIT_MS ) )
   {
      m_ip->task();
      delay( 1 );
   }

   if ( !m_ip->isConnected( m_tcpAddress ) )
   {
      TVMG_ERROR( "ModbusTCP connect timed out" );
      return false;
   }

   m_lastTcpActivity = millis();
   return true;
}

uint8_t ModbusMaster::waitFor( uint16_t transactionId )
{
   uint32_t start = millis();

   if ( m_kind == KIND_RTU )
   {
      while ( m_rtu->slave() && ( millis() - start < TRANSACTION_WAIT_MS ) )
      {
         m_rtu->task();
         delay( 1 );
      }
   }
   else if ( m_kind == KIND_TCP && transactionId )
   {
      while ( m_ip->isTransaction( transactionId ) && ( millis() - start < TRANSACTION_WAIT_MS ) )
      {
         m_ip->task();
         delay( 1 );
      }

      m_lastTcpActivity = millis();
   }

   if ( !m_transactionDone )
   {
      return MB_TIMEOUT;
   }

   return m_lastStatus;
}

uint8_t ModbusMaster::readWords( uint8_t slaveId,uint16_t address,uint16_t count,bool holding )
{
   clearResponseBuffer();

   if ( !m_ok || count == 0 || count > MAX_WORDS )
   {
      noteTransaction( false );
      return MB_FAILURE;
   }

   m_transactionDone = false;
   m_lastStatus = MB_TIMEOUT;
   s_active = this;

   uint16_t transactionId = 0;

   if ( m_kind == KIND_RTU )
   {
      if ( holding )
      {
         transactionId = m_rtu->readHreg( slaveId,address,m_response,count,onTransaction );
      }
      else
      {
         transactionId = m_rtu->readIreg( slaveId,address,m_response,count,onTransaction );
      }
   }
   else if ( m_kind == KIND_TCP )
   {
      if ( !ensureTcp() )
      {
         s_active = nullptr;
         noteTransaction( false );
         return MB_TIMEOUT;
      }

      delay( m_requestDelay );

      if ( holding )
      {
         transactionId = m_ip->readHreg( m_tcpAddress,address,m_response,count,onTransaction,slaveId );
      }
      else
      {
         transactionId = m_ip->readIreg( m_tcpAddress,address,m_response,count,onTransaction,slaveId );
      }
   }

   uint8_t status = MB_FAILURE;

   if ( !transactionId )
   {
      status = MB_FAILURE;
   }
   else
   {
      status = waitFor( transactionId );
   }

   s_active = nullptr;

   bool ok = ( status == MB_SUCCESS );
   noteTransaction( ok );

   if ( !ok )
   {
      clearResponseBuffer();
      TVMG_ERROR( "Modbus read %s slave %u addr %u count %u failed (%u)",
                  holding ? "holding" : "input",slaveId,address,count,status );
   }

   return status;
}

uint8_t ModbusMaster::readBits( uint8_t slaveId,uint16_t address,uint16_t count,bool coils )
{
   clearResponseBuffer();

   if ( !m_ok || count == 0 || count > MAX_BITS )
   {
      noteTransaction( false );
      return MB_FAILURE;
   }

   bool bits[ MAX_BITS ];
   memset( bits,0,sizeof( bits ) );

   m_transactionDone = false;
   m_lastStatus = MB_TIMEOUT;
   s_active = this;

   uint16_t transactionId = 0;

   if ( m_kind == KIND_RTU )
   {
      if ( coils )
      {
         transactionId = m_rtu->readCoil( slaveId,address,bits,count,onTransaction );
      }
      else
      {
         transactionId = m_rtu->readIsts( slaveId,address,bits,count,onTransaction );
      }
   }
   else if ( m_kind == KIND_TCP )
   {
      if ( !ensureTcp() )
      {
         s_active = nullptr;
         noteTransaction( false );
         return MB_TIMEOUT;
      }

      delay( m_requestDelay );

      if ( coils )
      {
         transactionId = m_ip->readCoil( m_tcpAddress,address,bits,count,onTransaction,slaveId );
      }
      else
      {
         transactionId = m_ip->readIsts( m_tcpAddress,address,bits,count,onTransaction,slaveId );
      }
   }

   uint8_t status = MB_FAILURE;

   if ( transactionId )
   {
      status = waitFor( transactionId );
   }

   s_active = nullptr;

   bool ok = ( status == MB_SUCCESS );
   noteTransaction( ok );

   if ( ok )
   {
      packBits( bits,count );
   }
   else
   {
      TVMG_ERROR( "Modbus read %s slave %u addr %u count %u failed (%u)",
                  coils ? "coils" : "discretes",slaveId,address,count,status );
   }

   return status;
}

uint8_t ModbusMaster::readCoils( uint8_t slaveId,uint16_t address,uint16_t count )
{
   return readBits( slaveId,address,count,true );
}

uint8_t ModbusMaster::readDiscreteInputs( uint8_t slaveId,uint16_t address,uint16_t count )
{
   return readBits( slaveId,address,count,false );
}

uint8_t ModbusMaster::readHoldingRegisters( uint8_t slaveId,uint16_t address,uint16_t count )
{
   return readWords( slaveId,address,count,true );
}

uint8_t ModbusMaster::readInputRegisters( uint8_t slaveId,uint16_t address,uint16_t count )
{
   return readWords( slaveId,address,count,false );
}
