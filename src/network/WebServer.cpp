/*
 * Copyright (c) 2026,  Peter Walton
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * This source code is licensed under the BSD-3-Clause License.
 * See the LICENSE file in the project root for full license text.
 */

//
// Initially from https://www.hackster.io/myhomethings/esp32-web-updater-and-spiffs-file-manager-cf8dc5
// 20th Dec. 2023
// No license attribution provided in the source code
//
// Subsequently reworked to fix edit (now using POST, not GET with long
// url's) and added download capablity.
//

#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <FS.h>
#include <ESPmDNS.h>
#include <Update.h>
#include <time.h>
#include <cJSON.h>
#include <vector>
#include <algorithm>

#include "src/config/Config.h"
#include "src/core/Measurement.h"

#include "src/userio/Display.h"

#include "src/network/WebServer.h"
#include "src/network/Update.h"
#include "src/network/html/common_css.h"
#include "src/network/html/edit_html.h"
#include "src/network/html/emon_html.h"
#include "src/network/html/history_html.h"
#include "src/network/html/manager_html.h"
#include "src/network/html/opensource_html.h"
#include "src/network/html/reboot_html.h"
#include "src/network/html/status_html.h"
#include "src/network/html/wifi_html.h"
#include "src/network/html/wizard_html.h"
#include "src/network/Networking.h"

// Need static here for web page template processing access

static Networking *s_networking = nullptr;

// should have password in a file somewhere for user modification

const char* http_username = "admin";
const char* http_password = "admin";

#define  DEFAULT_EXTENSION ".def"

bool   showAllFiles = false;
static char hiddenExtensions[][ 5 ] = { ".pub",".hid",DEFAULT_EXTENSION };

String allowedExtensionsForEdit = "txt, dat, def, pub";

String filesDropdownOptions = "";
String textareaContent = "";
String savePath = "";
String savePathInput = "";

const char* param_delete_path = "delete_path";
const char* param_edit_path = "edit_path";
const char* param_download_path = "download_path";
const char* param_edit_textarea = "edit_textarea";
const char* param_save_path = "save_path";

// For authentication - but we'll bypass it as not changing passwords anywhere
#if 0
#define AUTHENTICATE \
do \
   if(!request->authenticate(http_username, http_password)) \
   { \
      return request->requestAuthentication(); \
   } \
while( 0 )
#else
#define AUTHENTICATE \
do {} \
while( 0 )
#endif



//----------------------------------------------------------------------
// Additional section for options purposes

String optionsSection;

//----------------------------------------------------------------------

void resetFS()
{
   // Find default files and copy to their 'dat' equivalent - crude as
   // can't map to any other extension, would need a map somewhere but
   // good enough for now.

   File root = tvmgFileSys.open( "/" );

   while (true)
   {
      File entry = root.openNextFile();
      if (!entry)
      {
         break;
      }

      if ( !entry.isDirectory() )
      {
         String fileName = String( "/" ) + entry.name();
         if ( fileName.lastIndexOf( DEFAULT_EXTENSION ) != -1 )
         {
            String newName = fileName;
            newName.replace( DEFAULT_EXTENSION,".dat" );

            replaceFile( newName,fileName );
         }

         entry.close();
      }
   }

   root.close();
}

bool  isHiddenExtension( const String &filename )
{
   bool isHidden = false;

   for ( int i = 0; i < sizeof(hiddenExtensions) /  sizeof(hiddenExtensions[ 0 ]); i++ )
   {
      if ( filename.indexOf( hiddenExtensions[ i ] ) != -1 )
      {
         isHidden = true;
         break;
      }
   }

   String msg = filename;
   String add;
   msg += String( " is " );
   if ( isHidden )
   {
      add = "hidden";
   }
   else
   {
      add = "visible";
   }
   msg += add;
   TVMG_DEBUG( msg.c_str() );

   return isHidden;
}

String convertFileSize(const size_t bytes)
{
   size_t adjusted = bytes;

   if(adjusted < 10240)
   {
      return String( adjusted ) + " B";
   }
   else
   {
      adjusted += 1023;
      return String( adjusted / 1024 ) + " kB";
   }
}

String listDir(TVMGFileSystem &fs, const char * dirname, uint8_t levels)
{
  filesDropdownOptions = "";
  String listenFiles = "<table><tr><th id=\"first_td_th\">Folder: </th><th>";
  listenFiles += dirname;
  listenFiles += "</th></tr>";

  File root = fs.open(dirname);
  String fail = "";
  if(!root)
  {
    fail = " the folder cannot be opened";
    return fail;
  }
  if(!root.isDirectory())
  {
    fail = " this is not a folder";
    return fail;
  }

  File file = root.openNextFile();
  while(file)
  {
    if(file.isDirectory())
    {
      listenFiles += "<tr><td>Library: ";
      listenFiles += file.name();

      filesDropdownOptions += "<option value=\"";
      filesDropdownOptions += file.name();
      filesDropdownOptions += "\">";
      filesDropdownOptions += file.name();
      filesDropdownOptions += "</option>";

      listenFiles += "</td><td> - </td></tr>";

      if(levels)
      {
        listDir(tvmgFileSys, file.name(), levels -1);
      }
    }
    else
    {
      if ( showAllFiles || !isHiddenExtension( file.name() ) )
      {
         listenFiles += "<tr><td>";
         listenFiles += file.name();

         filesDropdownOptions += "<option value=\"";
         filesDropdownOptions += file.name();
         filesDropdownOptions += "\">";
         filesDropdownOptions += file.name();
         filesDropdownOptions += "</option>";

         listenFiles += " </td><td>\tSize: ";
         listenFiles += convertFileSize(file.size());
         listenFiles += "</td></tr>";
      }

      file.close();
    }
    file = root.openNextFile();
  }
  listenFiles += "</table>";
  return listenFiles;
}

String readFile(TVMGFileSystem &fs, const char * path)
{
   String fileContent = "";
   File file = fs.open(path, "r");

   if(!file || file.isDirectory())
   {
      return fileContent;
   }

   int count;
   while( ( count = file.read( scratchBuffer,SCRATCH_BUFFER_SIZE ) ) > 0 )
   {
      for ( int i = 0; i < count; i++ )
      {
         fileContent += static_cast<char>( scratchBuffer[ i ] );
      }
   }
   file.close();

   return fileContent;
}

void writeFile(TVMGFileSystem &fs, const char * path, const char * message)
{
   File file = fs.open(path, "w");

   if(!file)
   {
      return;
   }

   file.print(message);
   file.close();
}

void uploadFile(AsyncWebServerRequest *request, String filename, size_t index, uint8_t *data, size_t len, bool final)
{
  if(!index)
  {
    request->_tempFile = tvmgFileSys.open("/" + filename, "w");
  }
  if(len)
  {
    request->_tempFile.write(data, len);
  }
  if(final)
  {
    request->_tempFile.close();
    request->redirect("/manager");
  }
}

String processor(const String& var)
{
   if(var == "STYLE")
   {
      return( String( common_css ) );
   }

   if(var == "VERSION")
   {
      return( String( k_versionStr ) );
   }

   if(var == "UPTIME")
   {
      String uptime( "Uptime " );

      if ( s_networking )
      {
         Networking::Status state = s_networking->getStatus();

         time_t currentTime;

         time( &currentTime );
         uint32_t  secondsDiff = difftime( currentTime,state.startTime );

         uptime += String( secondsDiff / ( 24 * 3600 ),DEC );

         char timeStr[ 24 ];
         snprintf( timeStr,sizeof(timeStr)," days, %02u:%02u (hh:mm)",
                        (secondsDiff / 3600) % 24,(secondsDiff / 60) % 60 );

         uptime += String( timeStr );
      }
      return uptime;
   }

  if(var == "EDIT_FILENAME")
  {
     return savePath;
  }

  if(var == "IPADDR" )
  {
     String info( "IP: ");

     if ( s_networking )
     {
        Networking::Status state = s_networking->getStatus();
        info += state.ipAddr;
     }

     return info;
  }

  if(var == "WIFI" )
  {
    String wifiStr;

    if ( s_networking )
    {
      char line[ 32 ];

      Networking::Status state = s_networking->getStatus();

      snprintf( line,sizeof(line),"RSSI: %d dBm",state.RSSI );

      wifiStr = String( line );
   }

    return wifiStr;
  }

  if(var == "MODBUS")
  {
    uint32_t   sends,fails;

    getModbusStats( &sends,&fails );
    char line[ 36 ];

    if ( sends )
    {
       snprintf( line,sizeof(line),"MB: %u / %u",sends,fails );
    }
    else
    {
       snprintf( line,sizeof(line),"MB: N/A" );
    }

    return String( line );
  }

  if(var == "EMON")
  {
    char line[ 36 ];
    String emonStr( "EM: N/A" );

    if ( s_networking && GET_REGISTRY_INT( UPDATE_EMONCMS ) == 1 )
    {
      Networking::Status state = s_networking->getStatus();

      if ( state.emonSent )
      {
        snprintf( line,sizeof(line),"EM: %u / %u",state.emonSent,state.emonFails );
        emonStr = String( line );
      }
    }

    return emonStr;
  }

  if(var == "ALLOWED_EXTENSIONS_EDIT")
  {
    return allowedExtensionsForEdit;
  }
  if(var == "FS_FREE_BYTES")
  {
    return convertFileSize((tvmgFileSys.totalBytes() - tvmgFileSys.usedBytes()));
  }

  if(var == "FS_USED_BYTES")
  {
    return convertFileSize(tvmgFileSys.usedBytes());
  }

  if(var == "FS_TOTAL_BYTES")
  {
    return convertFileSize( tvmgFileSys.totalBytes() );
  }

  if(var == "LISTEN_FILES")
  {
    return listDir(tvmgFileSys, "/", 0);
  }

  if(var == "EDIT_FILES")
  {
    String editDropdown = "<select name=\"edit_path\" id=\"edit_path\">";
    editDropdown += "<option value=\"choose\">Select file to edit</option>";
    editDropdown += filesDropdownOptions;
    editDropdown += "</select>";
    return editDropdown;
  }

  if(var == "DELETE_FILES")
  {
    String deleteDropdown = "<select name=\"delete_path\" id=\"delete_path\">";
    deleteDropdown += "<option value=\"choose\">Select file to delete</option>";
    deleteDropdown += filesDropdownOptions;
    deleteDropdown += "</select>";
    return deleteDropdown;
  }

  if(var == "DOWNLOAD_FILES")
  {
    String downloadDropdown = "<select name=\"download_path\" id=\"download_path\">";
    downloadDropdown += "<option value=\"choose\">Select file to download</option>";
    downloadDropdown += filesDropdownOptions;
    downloadDropdown += "</select>";
    return downloadDropdown;
  }

  if(var == "TEXTAREA_CONTENT")
  {
    return textareaContent;
  }

  if(var == "SAVE_PATH_INPUT")
  {
    return "";
  }

   if(var == "OPTIONS_SECTION")
   {
      return optionsSection;
   }

   if(var == "GFX_LIBRARY")
   {
#if defined(TVMG_OLED)   
      return "<tr><td>U8g2</td><td>BSD 3-Clause</td><td>2.35.30</td></tr>";
#else
      return "";
#endif
   }

   return String( "N/A" );
}

void notFound(AsyncWebServerRequest *request)
{
  if ( s_networking && s_networking->inAPMode() )
  {
    request->redirect( String( "http://" ) + WiFi.softAPIP().toString() + "/wifi" );
    return;
  }
  request->send(404, "text/plain", "Page not found");
}

// We need to release the networking mutex when a GET request for the event
// logs has completed, so we create a subclass of AsyncFileResponse to do that.

class AsyncFileResponseWithMutex : public AsyncFileResponse
{
public:
   AsyncFileResponseWithMutex( TVMGFileSystem &fs,const String& path,const String& contentType )
            : AsyncFileResponse(fs.getFS(), path, contentType)
   {
   }

   // The destructor is called when the response is finished or the client disconnects
   virtual ~AsyncFileResponseWithMutex()
   {
      Networking::releaseNetworkMutex();
   }
};

WebServer::WebServer( Networking *networking )
        : m_webServer( nullptr ),
          m_otaEvents( nullptr ),
          m_statusEvents( nullptr ),
          m_networking( networking ),
          m_hiddenPage(),
          m_downloadFile()
{
   TVMG_DEBUG( "WebServer()" );

   s_networking = m_networking;

   if ( !tvmgFileSys )
   {
      TVMG_ERROR( "No filesystem for webserver" );
   }
   else
   {
      if ( GET_REGISTRY_INT( SHOW_ALL_FILES ) > 0 )
      {
         showAllFiles = true;
      }

      // Assign a random page for debugging if not set in config

      m_hiddenPage = GET_REGISTRY_STRING( HIDDEN_WEB_PAGE );
      if ( m_hiddenPage.indexOf( "debug" ) == -1 )
      {
         randomSeed( analogRead( 0 ) );
         int   ra = random( 1000000 );

         m_hiddenPage = "/dbg-";
         m_hiddenPage += String( ra,DEC );
      }

      TVMG_DEBUG( "Debug Page at %s",m_hiddenPage.c_str() );
   }
}

WebServer::~WebServer()
{
   TVMG_DEBUG( "~WebServer()" );

   delete m_updateManager;
   delete m_otaEvents;
   delete m_statusEvents;
   delete m_webServer;
}

// HTML for the check boxes and runtime info

const char *initialSSaverCheckbox = R"raw(
<div class="form-row">
  <span class="form-label">Display screen saver (activates after 5m)</span>
  <input id="ssaver" onchange="checkbox(this)" type="checkbox" checked>
</div>)raw";

const char *initalUdpCheckbox = R"raw(
<div class="form-row">
  <span class="form-label">UDP Debug Active</span>
  <input id="udpdebug" onchange="checkbox(this)" type="checkbox" checked>
</div>)raw";

const char *runtimeInfoButton = R"raw(
<div class="form-row">
  <span class="form-label">Generate Runtime Info (see logs)</span>
  <form method="POST" action="/runtimeinfo" target="_self">
    <input type="submit" value="Run">
  </form>
</div>)raw";

// Generate the options settings.  We need to generate this as any manager
// page refresh/reload will perform a GET for the page so we need to ensure
// the page reflects setting when reloaded.

void WebServer::generateOptionsSection()
{
#if defined(TVMG_OLED) || defined(TVMG_WAVESHARE_LCDB)
   optionsSection = initialSSaverCheckbox;

   // Has the screen saver been disabled ?

   if ( Display::getScreenSaverMode() == Display::Disabled )
   {
      optionsSection.replace( "checked","" );
   }
#else
   optionsSection = "";
#endif

   // Show the debug section, we can add lines here as required

   if ( GET_REGISTRY_INT( WEBPAGE_DEBUG_SECTION ) == 1 )
   {
      String udpCheckbox = initalUdpCheckbox;
      if ( getUdpDebugState() == DEBUG_OFF )
      {
         udpCheckbox.replace( "checked","" );
      }
      optionsSection += udpCheckbox;

      optionsSection += String( runtimeInfoButton );
   }
}

void WebServer::initialise()
{
   TVMG_DEBUG( "WebServer::initialise" );

   setupAsyncServer();
}

void WebServer::updateClients( const char *data )
{
   if ( m_statusEvents )
   {
      TVMG_MSG( "SSE update to web clients" );
      m_statusEvents->send( data,NULL,millis() );
   }
}

// --- The Server Handlers ---

void WebServer::setupAsyncServer()
{
   m_webServer = new AsyncWebServer( 80 );

   if ( !m_webServer )
   {
      TVMG_ERROR( ("Failed to create web server") );
   }
   else
   {
      setupEventSources();
      setupUpdateHandlers();
      setupFilesHandlers();
      setupControlHandlers();
      setupEmonHandlers();
      setupWifiHandlers();
      setupWizardHandlers();
      setupMiscHandlers();

      m_webServer->onNotFound(notFound);

      m_webServer->begin();
   }
}

extern UpdateManager *s_updateManager;

void WebServer::setupEventSources()
{
   m_otaEvents = new AsyncEventSource( "/events" );
   m_webServer->addHandler( m_otaEvents );

   m_updateManager = new UpdateManager( m_networking, m_otaEvents );
   s_updateManager = m_updateManager;

   m_statusEvents = new AsyncEventSource( "/telemetry" );
   m_webServer->addHandler( m_statusEvents );
}

void WebServer::setupUpdateHandlers()
{
    // Check for update, returns json back to the client 
    m_webServer->on("/check-update", HTTP_GET, [this](AsyncWebServerRequest *request)
    {
        UpdateManager::BinaryAsset asset = m_updateManager->getOtaAsset();
        
        if ( asset.url.length() > 0 )
        {
            String json = "{\"available\":true,\"version\":\"" + asset.version + "\"}";
            request->send(200, "application/json", json);
        }
        else
        {
            request->send(200, "application/json", "{\"available\":false}");
        }
    });

    m_webServer->on("/start-remote-update", HTTP_POST, [this](AsyncWebServerRequest *request)
    {
        // Respond immediately so the browser UI can switch to progress mode
        request->send(200, "text/plain", "OK");

        // Signal the UpdateManager/LoopTask to start the download using the pending asset
        m_updateManager->triggerPendingOtaUpdate();
    });

    m_webServer->on("/update", HTTP_POST, [&](AsyncWebServerRequest *request)
    {
        // The response handler (called after upload completes)
        bool ok = m_updateManager->finishLocalUpdate();
        request->send(200, "text/plain", ok ? "OK" : "FAIL");
    },
    [&](AsyncWebServerRequest *request, String filename, size_t index, uint8_t *data, size_t len, bool final)
    {
        // The upload handler (called for every chunk of the update file)
        size_t totalSize = request->contentLength();

        if (!index)
        {
            // Start of upload
            if (!m_updateManager->startLocalUpdate(filename, totalSize))
            {
                return;
            }
        }

        // Feed more data to the update
        if (!m_updateManager->feedLocalUpdateData(data, len))
        {
            return;
        }
    });
}

void WebServer::setupFilesHandlers()
{
   m_webServer->on("/edit", HTTP_GET, [this](AsyncWebServerRequest *request)
   {
      AUTHENTICATE;

      String fileName = "/" + request->getParam(param_edit_path)->value();

      TVMG_DEBUG( "Editing %s",fileName.c_str() );
      savePath = fileName;
      textareaContent = readFile(tvmgFileSys, fileName.c_str());
      request->send_P(200, "text/html", edit_html, processor);
   });

   m_webServer->on("/save", HTTP_POST, [](AsyncWebServerRequest *request)
   {
      AUTHENTICATE;

      if ( request->params() == 1 )
      {
         const AsyncWebParameter* param = request->getParam( static_cast<size_t> (0) );
         if ( param && ( param->name() == String( param_edit_textarea ) ) )
         {
            TVMG_DEBUG( "Saving %d bytes to %s",param->value().length(),savePath.c_str() );
            writeFile( tvmgFileSys, savePath.c_str(), param->value().c_str() );
         }
      }

      request->redirect("/manager");
   });

   m_webServer->on("/delete", HTTP_GET, [](AsyncWebServerRequest *request)
   {
      AUTHENTICATE;

      String fileName = "/" + request->getParam(param_delete_path)->value();
      TVMG_DEBUG( "Deleting %s",fileName.c_str() );

      if ( ! tvmgFileSys.remove(fileName.c_str()) )
      {
         TVMG_WARN( "Failed to delete %s",fileName.c_str() );
      }

      request->redirect("/manager");
   });

   m_webServer->on("/download", HTTP_GET, [this](AsyncWebServerRequest *request)
   {
      AUTHENTICATE;

      String fileName = "/" + request->getParam(param_download_path)->value();
      TVMG_DEBUG( "Downloading %s",fileName.c_str() );

      m_downloadFile = tvmgFileSys.open( fileName,"r" );

      AsyncWebServerResponse *response = request->beginChunkedResponse("text/plain", [ & ](uint8_t *buffer, size_t maxLen, size_t index) mutable -> size_t {

         // Needed to limit to 4 KiB otherwise larger files (> ~4 KiB) failed to
         // download, a fault it the webserver library perhaps.  The first maxlen passed
         // in is typically ~ 5600 bytes
         if ( maxLen > 4096 )
         {
            maxLen = 4096;
         }

         int len = m_downloadFile.read( buffer,maxLen );
         if ( !len )
         {
            m_downloadFile.close();
         }
         return len;
      });

      // Need to add the content-disposition header with filename attachment, and header
      // for chunked transfer.

      String headerValue( "attachment; filename=\"" );
      headerValue += request->getParam(param_download_path)->value();
      headerValue += "\"";

      response->addHeader("Content-Disposition",headerValue.c_str() );
      response->addHeader("Transfer-Encoding","chunked");

      request->send(response);
   });

   m_webServer->on("/upload", HTTP_POST, [](AsyncWebServerRequest *request)
   {
      // don't send a response as we will send a redirect in the uploadFile method
   }, uploadFile);
}

extern bool loopTestRequired;

void WebServer::setupControlHandlers()
{
   m_webServer->on("/reset", HTTP_POST, [](AsyncWebServerRequest *request)
   {
      AUTHENTICATE;

      TVMG_WARN( "Resetting..." );

      // reset files (set to defaults) and set factor reset marker, then reboot
      resetFS();
      setFactoryReset();

      request->send(200);

      delay( 500 );

      ESP.restart();
   });

   m_webServer->on("/checkbox", HTTP_GET, [this](AsyncWebServerRequest *request)
   {
      AUTHENTICATE;

      if (request->hasParam("item") && request->hasParam("state"))
      {
         handleCheckbox( request->getParam("item")->value(), request->getParam("state")->value() );
      }

      request->send( 200,"text/plain","OK" );
   });

   m_webServer->on("/runtimeinfo", HTTP_POST, [this](AsyncWebServerRequest *request)
   {
      AUTHENTICATE;

      getRunTimeInfo();
      debugSensorNameMap();

      loopTestRequired = true;

      request->send(204);
   });

   m_webServer->on("/reboot", HTTP_POST, [](AsyncWebServerRequest *request)
   {
      AUTHENTICATE;

      request->send_P(200, "text/html", reboot_html,processor);

      setRebootRequired();
   });
}

//----------------------------------------------------------------------
// Emoncms setup page, local JSON read/write, and async HTTPS proxy

namespace
{
   struct EmonProxyState
   {
      SemaphoreHandle_t mutex = nullptr;
      bool              busy = false;
      bool              done = false;
      uint32_t          jobId = 0;
      int               status = 0;
      String            method;
      String            path;
      String            reqBody;
      String            apiKeyOverride;
      String            respBody;
      Networking       *networking = nullptr;
   };

   EmonProxyState s_emonProxy;

   void emonProxyTask( void *param )
   {
      (void)param;
      String method, path, reqBody, apiKey;
      Networking *net = nullptr;

      xSemaphoreTake( s_emonProxy.mutex, portMAX_DELAY );
      method = s_emonProxy.method;
      path = s_emonProxy.path;
      reqBody = s_emonProxy.reqBody;
      apiKey = s_emonProxy.apiKeyOverride;
      net = s_emonProxy.networking;
      xSemaphoreGive( s_emonProxy.mutex );

      String resp;
      int code = net ? net->emoncmsApiRequest( method, path, reqBody, apiKey, resp ) : 500;

      xSemaphoreTake( s_emonProxy.mutex, portMAX_DELAY );
      s_emonProxy.status = code;
      s_emonProxy.respBody = resp;
      s_emonProxy.done = true;
      s_emonProxy.busy = false;
      xSemaphoreGive( s_emonProxy.mutex );

      vTaskDelete( NULL );
   }

   String readTextFileSafe( const char *path )
   {
      File f = tvmgFileSys.open( path, "r" );
      if ( !f || f.isDirectory() )
      {
         return "";
      }
      String out;
      out.reserve( f.size() + 1 );
      char buf[ 256 ];
      int n;
      while ( ( n = f.read( reinterpret_cast<uint8_t *>( buf ), sizeof( buf ) ) ) > 0 )
      {
         out.concat( buf, n );
      }
      f.close();
      return out;
   }

   void accumulatePostBody( AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total )
   {
      if ( index == 0 )
      {
         if ( total > 24576 )
         {
            return;
         }
         String *body = new String();
         body->reserve( total + 1 );
         request->_tempObject = body;
      }
      String *body = static_cast<String *>( request->_tempObject );
      if ( body && body->length() + len <= 24576 )
      {
         body->concat( reinterpret_cast<const char *>( data ), len );
      }
   }
}

void WebServer::setupEmonHandlers()
{
   if ( !s_emonProxy.mutex )
   {
      s_emonProxy.mutex = xSemaphoreCreateMutex();
   }

   m_webServer->on("/emoncms", HTTP_GET, [this](AsyncWebServerRequest *request)
   {
      AUTHENTICATE;
      request->send_P(200, "text/html", emon_html, processor);
   });

   m_webServer->on("/api/emon/local", HTTP_GET, [this](AsyncWebServerRequest *request)
   {
      AUTHENTICATE;

      const char *key = GET_REGISTRY_STRING( EMONCMS_APIKEY );
      bool hasKey = ( key && strlen( key ) > 0 );
      bool updEnabled = ( GET_REGISTRY_INT( UPDATE_EMONCMS ) == 1 );

      String lgStr = readTextFileSafe( "/lg.json" );
      String sensStr = readTextFileSafe( "/sensors.json" );

      cJSON *root = cJSON_CreateObject();
      cJSON_AddBoolToObject( root, "hasApiKey", hasKey );
      cJSON_AddBoolToObject( root, "updateEnabled", updEnabled );

      cJSON *lgJson = lgStr.length() ? cJSON_Parse( lgStr.c_str() ) : nullptr;
      cJSON_AddItemToObject( root, "lg", lgJson ? lgJson : cJSON_CreateNull() );

      cJSON *sensJson = sensStr.length() ? cJSON_Parse( sensStr.c_str() ) : nullptr;
      cJSON_AddItemToObject( root, "sensors", sensJson ? sensJson : cJSON_CreateNull() );

      char *rendered = cJSON_PrintUnformatted( root );
      cJSON_Delete( root );

      if ( rendered )
      {
         request->send( 200, "application/json", rendered );
         free( rendered );
      }
      else
      {
         request->send( 500, "application/json", "{\"success\":false,\"message\":\"JSON serialize failed\"}" );
      }
   });

   m_webServer->on("/api/emon/save", HTTP_POST, [this](AsyncWebServerRequest *request)
   {
      AUTHENTICATE;

      String *body = static_cast<String *>( request->_tempObject );
      request->_tempObject = nullptr;
      if ( !body )
      {
         request->send( 400, "application/json", "{\"success\":false,\"message\":\"Empty or oversized body\"}" );
         return;
      }

      cJSON *root = cJSON_Parse( body->c_str() );
      delete body;

      if ( !root )
      {
         request->send( 400, "application/json", "{\"success\":false,\"message\":\"Invalid JSON\"}" );
         return;
      }

      cJSON *apikeyItem = cJSON_GetObjectItem( root, "apikey" );
      if ( cJSON_IsString( apikeyItem ) && apikeyItem->valuestring && strlen( apikeyItem->valuestring ) > 0 )
      {
         SET_REGISTRY( EMONCMS_APIKEY, apikeyItem->valuestring );
         if ( m_networking )
         {
            m_networking->setEmoncmsApiKey( String( apikeyItem->valuestring ) );
         }
      }

      cJSON *updItem = cJSON_GetObjectItem( root, "updateEnabled" );
      if ( cJSON_IsBool( updItem ) )
      {
         SET_REGISTRY_INT( UPDATE_EMONCMS, cJSON_IsTrue( updItem ) ? 1 : 0 );
      }

      cJSON *lgItem = cJSON_GetObjectItem( root, "lg" );
      if ( cJSON_IsObject( lgItem ) )
      {
         char *lgOut = cJSON_PrintUnformatted( lgItem );
         if ( lgOut )
         {
            writeFile( tvmgFileSys, "/lg.json", lgOut );
            free( lgOut );
         }
      }

      cJSON *sensItem = cJSON_GetObjectItem( root, "sensors" );
      if ( cJSON_IsArray( sensItem ) )
      {
         char *sensOut = cJSON_PrintUnformatted( sensItem );
         if ( sensOut )
         {
            writeFile( tvmgFileSys, "/sensors.json", sensOut );
            free( sensOut );
         }
      }

      cJSON_Delete( root );
      request->send( 200, "application/json", "{\"success\":true}" );
   }, nullptr, accumulatePostBody);

   m_webServer->on("/api/emon/proxy", HTTP_GET, [this](AsyncWebServerRequest *request)
   {
      AUTHENTICATE;

      uint32_t reqJobId = request->hasParam( "jobId" ) ? request->getParam( "jobId" )->value().toInt() : 0;

      cJSON *root = cJSON_CreateObject();
      xSemaphoreTake( s_emonProxy.mutex, portMAX_DELAY );
      if ( reqJobId == 0 || reqJobId != s_emonProxy.jobId )
      {
         cJSON_AddBoolToObject( root, "done", true );
         cJSON_AddNumberToObject( root, "status", 404 );
         cJSON_AddStringToObject( root, "body", "{\"success\":false,\"message\":\"Unknown jobId\"}" );
      }
      else if ( !s_emonProxy.done )
      {
         cJSON_AddBoolToObject( root, "done", false );
      }
      else
      {
         cJSON_AddBoolToObject( root, "done", true );
         cJSON_AddNumberToObject( root, "status", s_emonProxy.status );
         cJSON_AddStringToObject( root, "body", s_emonProxy.respBody.c_str() );
         s_emonProxy.respBody = "";
      }
      xSemaphoreGive( s_emonProxy.mutex );

      char *out = cJSON_PrintUnformatted( root );
      cJSON_Delete( root );
      if ( out )
      {
         request->send( 200, "application/json", out );
         free( out );
      }
      else
      {
         request->send( 500, "application/json", "{\"done\":true,\"status\":500,\"body\":\"OOM\"}" );
      }
   });

   m_webServer->on("/api/emon/proxy", HTTP_POST, [this](AsyncWebServerRequest *request)
   {
      AUTHENTICATE;

      String *body = static_cast<String *>( request->_tempObject );
      request->_tempObject = nullptr;
      if ( !body )
      {
         request->send( 400, "application/json", "{\"success\":false,\"message\":\"Empty or oversized body\"}" );
         return;
      }

      cJSON *root = cJSON_Parse( body->c_str() );
      delete body;

      if ( !root )
      {
         request->send( 400, "application/json", "{\"success\":false,\"message\":\"Invalid JSON\"}" );
         return;
      }

      cJSON *mItem = cJSON_GetObjectItem( root, "method" );
      cJSON *pItem = cJSON_GetObjectItem( root, "path" );
      cJSON *bItem = cJSON_GetObjectItem( root, "body" );
      cJSON *kItem = cJSON_GetObjectItem( root, "apikey" );

      String method = ( cJSON_IsString( mItem ) && mItem->valuestring ) ? String( mItem->valuestring ) : String( "GET" );
      String path   = ( cJSON_IsString( pItem ) && pItem->valuestring ) ? String( pItem->valuestring ) : String( "" );
      String rbody  = ( cJSON_IsString( bItem ) && bItem->valuestring ) ? String( bItem->valuestring ) : String( "" );
      String key    = ( cJSON_IsString( kItem ) && kItem->valuestring ) ? String( kItem->valuestring ) : String( "" );
      cJSON_Delete( root );

      if ( !path.startsWith( "/" ) )
      {
         request->send( 400, "application/json", "{\"success\":false,\"message\":\"Invalid path\"}" );
         return;
      }

      xSemaphoreTake( s_emonProxy.mutex, portMAX_DELAY );
      if ( s_emonProxy.busy )
      {
         xSemaphoreGive( s_emonProxy.mutex );
         request->send( 409, "application/json", "{\"success\":false,\"message\":\"Proxy busy\"}" );
         return;
      }

      s_emonProxy.busy = true;
      s_emonProxy.done = false;
      s_emonProxy.jobId++;
      uint32_t jobId = s_emonProxy.jobId;
      s_emonProxy.method = method;
      s_emonProxy.path = path;
      s_emonProxy.reqBody = rbody;
      s_emonProxy.apiKeyOverride = key;
      s_emonProxy.respBody = "";
      s_emonProxy.networking = m_networking;
      xSemaphoreGive( s_emonProxy.mutex );

      BaseType_t ok = xTaskCreate( emonProxyTask, "emonProxy", 8192, nullptr, 1, nullptr );
      if ( ok != pdPASS )
      {
         xSemaphoreTake( s_emonProxy.mutex, portMAX_DELAY );
         s_emonProxy.busy = false;
         xSemaphoreGive( s_emonProxy.mutex );
         request->send( 500, "application/json", "{\"success\":false,\"message\":\"Failed to start proxy task\"}" );
         return;
      }

      String resp = String( "{\"jobId\":" ) + String( jobId ) + "}";
      request->send( 202, "application/json", resp );
   }, nullptr, accumulatePostBody);
}

void WebServer::setupWifiHandlers()
{
   m_webServer->on("/", HTTP_GET, [this](AsyncWebServerRequest *request)
   {
      if ( m_networking && m_networking->inAPMode() )
      {
         request->redirect( "/wifi" );
      }
      else if ( isSetupPending() )
      {
         request->redirect( "/wizard" );
      }
      else
      {
         request->redirect( "/manager" );
      }
   });

   m_webServer->on("/wifi", HTTP_GET, [this](AsyncWebServerRequest *request)
   {
      AUTHENTICATE;
      request->send_P( 200, "text/html", wifi_html, processor );
   });

   m_webServer->on("/api/wifi/scan", HTTP_GET, [this](AsyncWebServerRequest *request)
   {
      AUTHENTICATE;

      bool rescan = request->hasParam( "rescan" ) && ( request->getParam( "rescan" )->value() == "1" );
      int16_t n = WiFi.scanComplete();
      bool scanError = false;

      if ( rescan && n != WIFI_SCAN_RUNNING )
      {
         WiFi.scanDelete();
         n = WiFi.scanNetworks( true );
         TVMG_DEBUG( "WiFi rescan started: %d", n );
         if ( n == WIFI_SCAN_FAILED )
         {
            scanError = true;
         }
      }
      else if ( n == WIFI_SCAN_FAILED )
      {
         n = WiFi.scanNetworks( true );
         TVMG_DEBUG( "WiFi scan started: %d", n );
         if ( n == WIFI_SCAN_FAILED )
         {
            scanError = true;
         }
      }

      if ( n == WIFI_SCAN_RUNNING )
      {
         request->send( 200, "application/json", "{\"scanning\":true}" );
         return;
      }

      struct WifiEntry
      {
         String  ssid;
         int32_t rssi;
         bool    secure;
      };

      std::vector<WifiEntry> entries;
      entries.reserve( n > 0 ? n : 0 );

      for ( int16_t i = 0; i < n; i++ )
      {
         String ssid = WiFi.SSID( i );
         if ( ssid.length() == 0 )
         {
            continue;
         }

         int32_t rssi = WiFi.RSSI( i );
         bool secure = ( WiFi.encryptionType( i ) != WIFI_AUTH_OPEN );

         bool merged = false;
         for ( auto &e : entries )
         {
            if ( e.ssid == ssid )
            {
               if ( rssi > e.rssi )
               {
                  e.rssi = rssi;
                  e.secure = secure;
               }
               merged = true;
               break;
            }
         }

         if ( !merged )
         {
            entries.push_back( { ssid, rssi, secure } );
         }
      }

      std::sort( entries.begin(), entries.end(), []( const WifiEntry &a, const WifiEntry &b ) {
         return a.rssi > b.rssi;
      } );

      const char *cfgSsid = GET_REGISTRY_STRING( WIFI_SSID );
      const char *cfgPass = GET_REGISTRY_STRING( WIFI_PASSWORD );
      const char *mdns = GET_REGISTRY_STRING( MDNS_NAME );

      cJSON *root = cJSON_CreateObject();
      cJSON_AddBoolToObject( root, "scanning", false );
      cJSON_AddBoolToObject( root, "scanError", scanError );
      cJSON_AddStringToObject( root, "configuredSsid", cfgSsid ? cfgSsid : "" );
      cJSON_AddBoolToObject( root, "hasPassword", ( cfgPass && strlen( cfgPass ) > 0 ) );
      cJSON_AddStringToObject( root, "mdnsName", ( mdns && strlen( mdns ) > 0 ) ? mdns : "tvmg" );
      cJSON_AddBoolToObject( root, "inApMode", ( m_networking && m_networking->inAPMode() ) );

      cJSON *arr = cJSON_CreateArray();
      for ( const auto &e : entries )
      {
         cJSON *item = cJSON_CreateObject();
         cJSON_AddStringToObject( item, "ssid", e.ssid.c_str() );
         cJSON_AddNumberToObject( item, "rssi", e.rssi );
         cJSON_AddBoolToObject( item, "secure", e.secure );
         cJSON_AddItemToArray( arr, item );
      }
      cJSON_AddItemToObject( root, "networks", arr );

      char *rendered = cJSON_PrintUnformatted( root );
      cJSON_Delete( root );

      if ( rendered )
      {
         request->send( 200, "application/json", rendered );
         free( rendered );
      }
      else
      {
         request->send( 500, "application/json", "{\"scanning\":false,\"networks\":[]}" );
      }
   });

   m_webServer->on("/api/wifi/save", HTTP_POST, [this](AsyncWebServerRequest *request)
   {
      AUTHENTICATE;

      String *body = static_cast<String *>( request->_tempObject );
      request->_tempObject = nullptr;
      if ( !body )
      {
         request->send( 400, "application/json", "{\"success\":false,\"message\":\"Empty or oversized body\"}" );
         return;
      }

      cJSON *root = cJSON_Parse( body->c_str() );
      delete body;

      if ( !root )
      {
         request->send( 400, "application/json", "{\"success\":false,\"message\":\"Invalid JSON\"}" );
         return;
      }

      cJSON *ssidItem = cJSON_GetObjectItem( root, "ssid" );
      cJSON *passItem = cJSON_GetObjectItem( root, "password" );

      String ssid = ( cJSON_IsString( ssidItem ) && ssidItem->valuestring ) ? String( ssidItem->valuestring ) : String( "" );
      String pass = ( cJSON_IsString( passItem ) && passItem->valuestring ) ? String( passItem->valuestring ) : String( "" );
      cJSON_Delete( root );

      ssid.trim();
      if ( ssid.length() == 0 )
      {
         request->send( 400, "application/json", "{\"success\":false,\"message\":\"SSID cannot be empty\"}" );
         return;
      }
      if ( ssid.length() >= MAX_VALUE_LENGTH || pass.length() >= MAX_VALUE_LENGTH )
      {
         request->send( 400, "application/json", "{\"success\":false,\"message\":\"SSID or password too long\"}" );
         return;
      }

      const char *existingSsid = GET_REGISTRY_STRING( WIFI_SSID );
      bool sameSsid = ( existingSsid && ssid == String( existingSsid ) );

      TVMG_MSG( "WiFi commissioning: saving SSID [%s]", ssid.c_str() );
      SET_REGISTRY( WIFI_SSID, ssid.c_str() );
      if ( pass.length() > 0 || !sameSsid )
      {
         SET_REGISTRY( WIFI_PASSWORD, pass.c_str() );
      }

      const char *mdns = GET_REGISTRY_STRING( MDNS_NAME );
      cJSON *resp = cJSON_CreateObject();
      cJSON_AddBoolToObject( resp, "success", true );
      cJSON_AddStringToObject( resp, "mdnsName", ( mdns && strlen( mdns ) > 0 ) ? mdns : "tvmg" );
      cJSON_AddBoolToObject( resp, "inApMode", ( m_networking && m_networking->inAPMode() ) );

      char *rendered = cJSON_PrintUnformatted( resp );
      cJSON_Delete( resp );

      if ( rendered )
      {
         request->send( 200, "application/json", rendered );
         free( rendered );
      }
      else
      {
         request->send( 200, "application/json", "{\"success\":true}" );
      }

      setRebootRequired();
   }, nullptr, accumulatePostBody);
}

void WebServer::setupWizardHandlers()
{
   m_webServer->on("/wizard", HTTP_GET, [this](AsyncWebServerRequest *request)
   {
      AUTHENTICATE;
      request->send_P( 200, "text/html", wizard_html, processor );
   });

   m_webServer->on("/wizard/complete", HTTP_POST, [this](AsyncWebServerRequest *request)
   {
      AUTHENTICATE;
      TVMG_MSG( "Configuration wizard completed" );
      setSetupPending( false );
      request->redirect( "/manager" );
   });

   m_webServer->on("/api/wizard/config", HTTP_GET, [this](AsyncWebServerRequest *request)
   {
      AUTHENTICATE;

      const char *ssid = GET_REGISTRY_STRING( WIFI_SSID );
      const char *wifiPass = GET_REGISTRY_STRING( WIFI_PASSWORD );
      const char *mdns = GET_REGISTRY_STRING( MDNS_NAME );
      const char *updMode = GET_REGISTRY_STRING( UPDATE_MODE );
      const char *updGroup = GET_REGISTRY_STRING( UPDATE_GROUP );

      bool emailEn = ( GET_REGISTRY_INT( SEND_EMAILS ) == 1 );
      const char *smtpHost = GET_REGISTRY_STRING( SMTP_HOST );
      int32_t smtpPort = GET_REGISTRY_INT( SMTP_PORT );
      const char *acctEmail = GET_REGISTRY_STRING( ACCOUNT_EMAIL );
      const char *acctPass = GET_REGISTRY_STRING( ACCOUNT_PASSWORD );
      const char *rcptEmail = GET_REGISTRY_STRING( RECIPIENT_EMAIL );
      int32_t dailyHour = GET_REGISTRY_INT( DAILY_EMAIL_HOUR );

      // Parse /sensors.json for existing LGHEATPUMP entry
      bool lgActive = true;
      int lgSeries = 4;
      int lgAddress = 8;
      bool lgLogTarget = true;
      int lgFlowIdle = 0;

      String sensStr = readTextFileSafe( "/sensors.json" );
      if ( sensStr.length() > 0 )
      {
         cJSON *sensArr = cJSON_Parse( sensStr.c_str() );
         if ( cJSON_IsArray( sensArr ) )
         {
            lgActive = false;
            cJSON *item = nullptr;
            cJSON_ArrayForEach( item, sensArr )
            {
               cJSON *t = cJSON_GetObjectItem( item, "type" );
               if ( cJSON_IsString( t ) && t->valuestring && strcmp( t->valuestring, "LGHEATPUMP" ) == 0 )
               {
                  lgActive = true;
                  cJSON *ser = cJSON_GetObjectItem( item, "series" );
                  if ( cJSON_IsNumber( ser ) ) lgSeries = ser->valueint;

                  cJSON *addr = cJSON_GetObjectItem( item, "address" );
                  if ( cJSON_IsNumber( addr ) ) lgAddress = addr->valueint;

                  cJSON *lt = cJSON_GetObjectItem( item, "logHeatingTargetChanges" );
                  if ( cJSON_IsBool( lt ) ) lgLogTarget = cJSON_IsTrue( lt );

                  cJSON *fl = cJSON_GetObjectItem( item, "flowInNotHeating" );
                  if ( cJSON_IsNumber( fl ) ) lgFlowIdle = fl->valueint;
                  break;
               }
            }
         }
         if ( sensArr ) cJSON_Delete( sensArr );
      }

      cJSON *root = cJSON_CreateObject();

      cJSON *net = cJSON_CreateObject();
      cJSON_AddStringToObject( net, "ssid", ssid ? ssid : "" );
      cJSON_AddBoolToObject( net, "hasPassword", ( wifiPass && strlen( wifiPass ) > 0 ) );
      cJSON_AddStringToObject( net, "mdnsName", ( mdns && strlen( mdns ) > 0 ) ? mdns : "tvmg" );
      cJSON_AddItemToObject( root, "network", net );

      cJSON *upd = cJSON_CreateObject();
      cJSON_AddStringToObject( upd, "mode", ( updMode && strlen( updMode ) > 0 ) ? updMode : "manual" );
      cJSON_AddStringToObject( upd, "group", ( updGroup && strlen( updGroup ) > 0 ) ? updGroup : "release" );
      cJSON_AddItemToObject( root, "update", upd );

      cJSON *em = cJSON_CreateObject();
      cJSON_AddBoolToObject( em, "enabled", emailEn );
      cJSON_AddStringToObject( em, "smtpHost", ( smtpHost && strlen( smtpHost ) > 0 ) ? smtpHost : "smtp.gmail.com" );
      cJSON_AddNumberToObject( em, "smtpPort", ( smtpPort > 0 && smtpPort <= 65535 ) ? smtpPort : 465 );
      cJSON_AddStringToObject( em, "accountEmail", acctEmail ? acctEmail : "" );
      cJSON_AddBoolToObject( em, "hasPassword", ( acctPass && strlen( acctPass ) > 0 ) );
      cJSON_AddStringToObject( em, "recipientEmail", rcptEmail ? rcptEmail : "" );
      cJSON_AddNumberToObject( em, "dailyHour", ( dailyHour >= 0 && dailyHour <= 23 ) ? dailyHour : 0 );
      cJSON_AddItemToObject( root, "email", em );

      cJSON *lg = cJSON_CreateObject();
      cJSON_AddBoolToObject( lg, "active", lgActive );
      cJSON_AddNumberToObject( lg, "series", lgSeries );
      cJSON_AddNumberToObject( lg, "address", lgAddress );
      cJSON_AddBoolToObject( lg, "logHeatingTargetChanges", lgLogTarget );
      cJSON_AddNumberToObject( lg, "flowInNotHeating", lgFlowIdle );
      cJSON_AddItemToObject( root, "lg", lg );

      char *rendered = cJSON_PrintUnformatted( root );
      cJSON_Delete( root );

      if ( rendered )
      {
         request->send( 200, "application/json", rendered );
         free( rendered );
      }
      else
      {
         request->send( 500, "application/json", "{\"success\":false,\"message\":\"JSON serialize failed\"}" );
      }
   });

   m_webServer->on("/api/wizard/save", HTTP_POST, [this](AsyncWebServerRequest *request)
   {
      AUTHENTICATE;

      String *body = static_cast<String *>( request->_tempObject );
      request->_tempObject = nullptr;
      if ( !body )
      {
         request->send( 400, "application/json", "{\"success\":false,\"message\":\"Empty or oversized body\"}" );
         return;
      }

      cJSON *root = cJSON_Parse( body->c_str() );
      delete body;

      if ( !root )
      {
         request->send( 400, "application/json", "{\"success\":false,\"message\":\"Invalid JSON\"}" );
         return;
      }

      // 1. Networking
      String savedMdns = "tvmg";
      cJSON *net = cJSON_GetObjectItem( root, "network" );
      if ( cJSON_IsObject( net ) )
      {
         cJSON *ssidItem = cJSON_GetObjectItem( net, "ssid" );
         if ( cJSON_IsString( ssidItem ) && ssidItem->valuestring )
         {
            String ssid( ssidItem->valuestring );
            ssid.trim();
            if ( ssid.length() == 0 || ssid.length() >= MAX_VALUE_LENGTH )
            {
               cJSON_Delete( root );
               request->send( 400, "application/json", "{\"success\":false,\"message\":\"Invalid WiFi SSID\"}" );
               return;
            }
            SET_REGISTRY( WIFI_SSID, ssid.c_str() );
         }

         cJSON *passItem = cJSON_GetObjectItem( net, "password" );
         if ( cJSON_IsString( passItem ) && passItem->valuestring && strlen( passItem->valuestring ) > 0 )
         {
            if ( strlen( passItem->valuestring ) >= MAX_VALUE_LENGTH )
            {
               cJSON_Delete( root );
               request->send( 400, "application/json", "{\"success\":false,\"message\":\"WiFi password too long\"}" );
               return;
            }
            SET_REGISTRY( WIFI_PASSWORD, passItem->valuestring );
         }

         cJSON *mdnsItem = cJSON_GetObjectItem( net, "mdnsName" );
         if ( cJSON_IsString( mdnsItem ) && mdnsItem->valuestring )
         {
            String mdns( mdnsItem->valuestring );
            mdns.trim();
            if ( mdns.length() == 0 || mdns.length() >= MAX_VALUE_LENGTH )
            {
               cJSON_Delete( root );
               request->send( 400, "application/json", "{\"success\":false,\"message\":\"Invalid mDNS name\"}" );
               return;
            }
            SET_REGISTRY( MDNS_NAME, mdns.c_str() );
            savedMdns = mdns;
         }
      }

      // 2. OTA Update
      cJSON *upd = cJSON_GetObjectItem( root, "update" );
      if ( cJSON_IsObject( upd ) )
      {
         cJSON *modeItem = cJSON_GetObjectItem( upd, "mode" );
         if ( cJSON_IsString( modeItem ) && modeItem->valuestring )
         {
            const char *m = ( strcmp( modeItem->valuestring, "auto" ) == 0 ) ? "auto" : "manual";
            SET_REGISTRY( UPDATE_MODE, m );
         }

         cJSON *grpItem = cJSON_GetObjectItem( upd, "group" );
         if ( cJSON_IsString( grpItem ) && grpItem->valuestring )
         {
            const char *g = "release";
            if ( strcmp( grpItem->valuestring, "alpha" ) == 0 ) g = "alpha";
            else if ( strcmp( grpItem->valuestring, "beta" ) == 0 ) g = "beta";
            SET_REGISTRY( UPDATE_GROUP, g );
         }
      }

      // 3. Email
      cJSON *em = cJSON_GetObjectItem( root, "email" );
      if ( cJSON_IsObject( em ) )
      {
         cJSON *enItem = cJSON_GetObjectItem( em, "enabled" );
         bool enabled = cJSON_IsBool( enItem ) && cJSON_IsTrue( enItem );
         SET_REGISTRY_INT( SEND_EMAILS, enabled ? 1 : 0 );

         if ( enabled )
         {
            cJSON *hostItem = cJSON_GetObjectItem( em, "smtpHost" );
            if ( cJSON_IsString( hostItem ) && hostItem->valuestring && strlen( hostItem->valuestring ) < MAX_VALUE_LENGTH )
            {
               SET_REGISTRY( SMTP_HOST, hostItem->valuestring );
            }

            cJSON *portItem = cJSON_GetObjectItem( em, "smtpPort" );
            if ( cJSON_IsNumber( portItem ) && portItem->valueint >= 1 && portItem->valueint <= 65535 )
            {
               SET_REGISTRY_INT( SMTP_PORT, portItem->valueint );
            }

            cJSON *acctItem = cJSON_GetObjectItem( em, "accountEmail" );
            if ( cJSON_IsString( acctItem ) && acctItem->valuestring && strlen( acctItem->valuestring ) < MAX_VALUE_LENGTH )
            {
               SET_REGISTRY( ACCOUNT_EMAIL, acctItem->valuestring );
            }

            cJSON *acctPassItem = cJSON_GetObjectItem( em, "accountPassword" );
            if ( cJSON_IsString( acctPassItem ) && acctPassItem->valuestring &&
                 strlen( acctPassItem->valuestring ) > 0 && strlen( acctPassItem->valuestring ) < MAX_VALUE_LENGTH )
            {
               SET_REGISTRY( ACCOUNT_PASSWORD, acctPassItem->valuestring );
            }

            cJSON *rcptItem = cJSON_GetObjectItem( em, "recipientEmail" );
            if ( cJSON_IsString( rcptItem ) && rcptItem->valuestring && strlen( rcptItem->valuestring ) < MAX_VALUE_LENGTH )
            {
               SET_REGISTRY( RECIPIENT_EMAIL, rcptItem->valuestring );
            }

            cJSON *hrItem = cJSON_GetObjectItem( em, "dailyHour" );
            if ( cJSON_IsNumber( hrItem ) && hrItem->valueint >= 0 && hrItem->valueint <= 23 )
            {
               SET_REGISTRY_INT( DAILY_EMAIL_HOUR, hrItem->valueint );
            }
         }
      }

      // 4. LG ThermaV Setup (/sensors.json)
      cJSON *lg = cJSON_GetObjectItem( root, "lg" );
      if ( cJSON_IsObject( lg ) )
      {
         cJSON *actItem = cJSON_GetObjectItem( lg, "active" );
         bool lgActive = !cJSON_IsBool( actItem ) || cJSON_IsTrue( actItem );

         String sensStr = readTextFileSafe( "/sensors.json" );
         cJSON *sensArr = sensStr.length() > 0 ? cJSON_Parse( sensStr.c_str() ) : nullptr;
         if ( !cJSON_IsArray( sensArr ) )
         {
            if ( sensArr ) cJSON_Delete( sensArr );
            sensArr = cJSON_CreateArray();
         }

         if ( lgActive )
         {
            int series = 4;
            int addr = 8;
            bool logTarget = true;
            int flowIdle = 0;

            cJSON *sItem = cJSON_GetObjectItem( lg, "series" );
            if ( cJSON_IsNumber( sItem ) && ( sItem->valueint == 3 || sItem->valueint == 4 ) ) series = sItem->valueint;

            cJSON *aItem = cJSON_GetObjectItem( lg, "address" );
            if ( cJSON_IsNumber( aItem ) && aItem->valueint >= 0 && aItem->valueint <= 255 ) addr = aItem->valueint;

            cJSON *ltItem = cJSON_GetObjectItem( lg, "logHeatingTargetChanges" );
            if ( cJSON_IsBool( ltItem ) ) logTarget = cJSON_IsTrue( ltItem );

            cJSON *fItem = cJSON_GetObjectItem( lg, "flowInNotHeating" );
            if ( cJSON_IsNumber( fItem ) && fItem->valueint >= 0 && fItem->valueint <= 100 ) flowIdle = fItem->valueint;

            cJSON *lgObj = nullptr;
            cJSON *item = nullptr;
            cJSON_ArrayForEach( item, sensArr )
            {
               cJSON *t = cJSON_GetObjectItem( item, "type" );
               if ( cJSON_IsString( t ) && t->valuestring && strcmp( t->valuestring, "LGHEATPUMP" ) == 0 )
               {
                  lgObj = item;
                  break;
               }
            }

            if ( !lgObj )
            {
               lgObj = cJSON_CreateObject();
               cJSON_AddStringToObject( lgObj, "type", "LGHEATPUMP" );
               cJSON_AddStringToObject( lgObj, "name", "ThermaV" );
               cJSON_AddItemToArray( sensArr, lgObj );
            }

            cJSON_DeleteItemFromObject( lgObj, "series" );
            cJSON_AddNumberToObject( lgObj, "series", series );

            cJSON_DeleteItemFromObject( lgObj, "address" );
            cJSON_AddNumberToObject( lgObj, "address", addr );

            cJSON_DeleteItemFromObject( lgObj, "logHeatingTargetChanges" );
            cJSON_AddBoolToObject( lgObj, "logHeatingTargetChanges", logTarget );

            cJSON_DeleteItemFromObject( lgObj, "flowInNotHeating" );
            cJSON_AddNumberToObject( lgObj, "flowInNotHeating", flowIdle );
         }
         else
         {
            int idx = 0;
            while ( idx < cJSON_GetArraySize( sensArr ) )
            {
               cJSON *item = cJSON_GetArrayItem( sensArr, idx );
               cJSON *t = cJSON_GetObjectItem( item, "type" );
               if ( cJSON_IsString( t ) && t->valuestring && strcmp( t->valuestring, "LGHEATPUMP" ) == 0 )
               {
                  cJSON_DeleteItemFromArray( sensArr, idx );
               }
               else
               {
                  idx++;
               }
            }
         }

         char *sensOut = cJSON_Print( sensArr );
         cJSON_Delete( sensArr );
         if ( sensOut )
         {
            writeFile( tvmgFileSys, "/sensors.json", sensOut );
            free( sensOut );
         }
      }

      cJSON_Delete( root );

      TVMG_MSG( "Configuration wizard settings saved" );
      setSetupPending( false );

      cJSON *resp = cJSON_CreateObject();
      cJSON_AddBoolToObject( resp, "success", true );
      cJSON_AddStringToObject( resp, "mdnsName", savedMdns.c_str() );
      char *rendered = cJSON_PrintUnformatted( resp );
      cJSON_Delete( resp );

      if ( rendered )
      {
         request->send( 200, "application/json", rendered );
         free( rendered );
      }
      else
      {
         request->send( 200, "application/json", "{\"success\":true}" );
      }
   }, nullptr, accumulatePostBody);
}

void WebServer::setupMiscHandlers()
{
   m_webServer->on("/manager", HTTP_GET, [this](AsyncWebServerRequest *request)
   {
      AUTHENTICATE;
      if ( ( !m_networking || !m_networking->inAPMode() ) && isSetupPending() )
      {
         request->redirect( "/wizard" );
         return;
      }
      generateOptionsSection();

      request->send_P(200, "text/html", manager_html, processor);
   });

   m_webServer->on("/opensource", HTTP_GET, [this](AsyncWebServerRequest *request)
   {
      AUTHENTICATE;

      request->send_P(200, "text/html", credits_html, processor);
   });

   m_webServer->on("/json", HTTP_GET, [this](AsyncWebServerRequest *request)
   {
      AUTHENTICATE;

      Measurement *measurement = Measurement::instance();
      bool sent = false;

      if ( measurement )
      {
         char *json = measurement->getSampleJSON();

         if ( json )
         {
            request->send( 200,"application/json",json );
            free( json );
            sent = true;
         }
      }

      if ( !sent  )
      {
         request->send( 500,"text/plain","JSON Generation Failed" );
      }
   });

   m_webServer->on("/status", HTTP_GET, [this](AsyncWebServerRequest *request)
   {
      AUTHENTICATE;

      request->send( 200,"text/html",status_html );
   });

   // event logs - we take the network mutex and release in the completion callback
   // if it doesn't complete the main loop() should timeout on mutex and reboot

   m_webServer->on( LGSTATUS_LOG_HTML,HTTP_GET,[this](AsyncWebServerRequest *request )
   {
      TVMG_DEBUG( "Get %s",LGSTATUS_LOG_HTML );
      if ( Networking::takeNetworkMutex(10000) == 1 )
      {
         AsyncFileResponseWithMutex *response = new AsyncFileResponseWithMutex( tvmgFileSys,LGSTATUS_LOG_HTML,"text/html" );

        if ( response->code() == 404 )
        {
            delete response;
            Networking::releaseNetworkMutex();
            request->send( 404 );

            TVMG_WARN( "GET %s failed, 404",LGSTATUS_LOG_HTML );
        }
        else
        {
            // The WebServer takes ownership of the 'response' pointer so will delete it on complete
            request->send(response);
        }
      }
      else
      {
         request->send(503, "text/plain", "Log File Busy");

         TVMG_WARN( "Can't acquire nw mutex for %s GET",LGSTATUS_LOG_HTML );
      }
   });

   m_webServer->on( LGSTATUS_YESTERDAY,HTTP_GET,[this](AsyncWebServerRequest *request )
   {
      TVMG_DEBUG( "Get %s",LGSTATUS_YESTERDAY );
      if ( Networking::takeNetworkMutex(10000) == 1 )
      {
         AsyncFileResponseWithMutex *response = new AsyncFileResponseWithMutex( tvmgFileSys,LGSTATUS_YESTERDAY,"text/html" );

        if ( response->code() == 404 )
        {
            delete response;
            Networking::releaseNetworkMutex();
            request->send( 404 );

            TVMG_WARN( "GET %s failed, 404",LGSTATUS_LOG_HTML );
        }
        else
        {
            request->send(response);
        }
      }
      else
      {
         request->send(503, "text/plain", "Rollover Log File Busy");

         TVMG_WARN( "Can't acquire nw mutex for %s GET",LGSTATUS_LOG_HTML );
      }
   });

   m_webServer->on("/history", HTTP_GET, [this](AsyncWebServerRequest *request)
   {
      AUTHENTICATE;
      request->send_P(200, "text/html", history_html,processor);
   });

   m_webServer->on(m_hiddenPage.c_str(), HTTP_GET, [](AsyncWebServerRequest *request)
   {
      if ( GET_REGISTRY_INT( DEBUGPAGE_HWRESET ) == 1 )
      {
         hwReset();
      }

      AUTHENTICATE;

      if ( Networking::takeNetworkMutex( 100 ) == 1 )
      {
         getRunTimeInfo();
         Networking::releaseNetworkMutex();

         if ( GET_REGISTRY_INT( DEBUGPAGE_CPU0_TASKWDT ) == 1 )
         {
            // cause task watchog
            uint32_t start = millis();
            int dummy = 0;
            while( millis() - start < 180000 )
            {
               dummy++;
            }
         }
      }
      request->send(200);
   });
}

void  WebServer::handleCheckbox( const String &item,const String &state )
{
   bool active = (state == "1");

   TVMG_MSG( "Checkbox item %s state (%s)",item.c_str(),state.c_str() );

   if ( item == "ssaver" )
   {
      Display::ScreenSaverMode mode = (active ? Display::Enabled : Display::Disabled );
      Display::setScreenSaverMode( mode );
   }
   else if ( item == "udpdebug" )
   {
      setUdpDebugState( (active ? DEBUG_ON : DEBUG_OFF) );
   }

   generateOptionsSection();
}

