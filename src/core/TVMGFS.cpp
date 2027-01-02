/*
 * Copyright (c) 2026,  Peter Walton
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * This source code is licensed under the BSD-3-Clause License.
 * See the LICENSE file in the project root for full license text.
 */



#if defined(TVMG_LITTLEFS)
   #include <LittleFS.h>
   #define TVMG_FS_INSTANCE LittleFS
   #define TVMG_FS_TYPE_NAME "LittleFS"
   #define TVMG_PARTITION_NAME "primary"
   #define TVMG_RECOVERY_PARTITION_NAME "recovery"
#elif defined(TVMG_SPIFFS)
   #include <SPIFFS.h>
   #define TVMG_FS_INSTANCE SPIFFS
   #define TVMG_FS_TYPE_NAME "SPIFFS"
   #define TVMG_PARTITION_NAME "spiffs"
#else
   #error "Must define either TVMG_LITTLEFS or TVMG_SPIFFS"
#endif

#include <vector>

#include "src/config/Config.h"

TVMGFileSystem tvmgFileSys;

TVMGFileSystem::TVMGFileSystem()
   : m_isMounted( false )
{
   TVMG_MSG( "TVMGFileSystem for %s",typeName() );
}

File TVMGFileSystem::open( const String& path,const char* mode )
{
   return TVMG_FS_INSTANCE.open( path,mode );
}

bool TVMGFileSystem::exists( const String& path )
{
   return TVMG_FS_INSTANCE.exists( path );
}

bool TVMGFileSystem::remove( const String& path )
{
   return TVMG_FS_INSTANCE.remove(path);
}

bool TVMGFileSystem::rename( const char* pathFrom, const char* pathTo )
{
   return TVMG_FS_INSTANCE.rename( pathFrom,pathTo );
}

bool TVMGFileSystem::mkdir( const String& path )
{
   return TVMG_FS_INSTANCE.mkdir(path);
}

bool TVMGFileSystem::rmdir( const String& path )
{
   return TVMG_FS_INSTANCE.rmdir(path);
}

bool TVMGFileSystem::begin( bool formatOnFail )
{
   TVMG_MSG( "Mounting %s%s", TVMG_PARTITION_NAME,(formatOnFail ? ",format on fail" : "" ) );

   // We call begin() on the system singleton (TVMG_FS_INSTANCE)
   // This avoids the Guru Meditation crash caused by duplicate instances
   // And we may have more than 1 partition, so mount the 'root' partition.

   const char *mountPath = "/" TVMG_PARTITION_NAME;

   // begin( formatOnFail, basePath, maxOpenFiles, partitionName )

   m_isMounted = TVMG_FS_INSTANCE.begin( formatOnFail,mountPath,10,TVMG_PARTITION_NAME );

   TVMG_MSG( "%s %s", typeName(), (m_isMounted ? "mounted" : "failed" ) );

   return m_isMounted;
}

fs::FS& TVMGFileSystem::getFS()
{
   return TVMG_FS_INSTANCE;
}

size_t TVMGFileSystem::totalBytes()
{
   size_t total = TVMG_FS_INSTANCE.totalBytes();

#if defined(TVMG_SPIFFS)
   total *= 0.75f;
#endif

   return total;
}

size_t TVMGFileSystem::usedBytes()
{
   return TVMG_FS_INSTANCE.usedBytes();
}

bool TVMGFileSystem::format()
{
   return TVMG_FS_INSTANCE.format();
}

namespace
{
   bool copyFileBetweenFS( fs::FS &srcFS, const String &srcPath, fs::FS &dstFS, const String &dstPath )
   {
      File src = srcFS.open( srcPath, "r" );
      if ( !src || src.isDirectory() )
      {
         if ( src ) src.close();
         TVMG_ERROR( "Factory reset: failed to open source %s", srcPath.c_str() );
         return false;
      }

      File dst = dstFS.open( dstPath, "w" );
      if ( !dst )
      {
         src.close();
         TVMG_ERROR( "Factory reset: failed to open destination %s", dstPath.c_str() );
         return false;
      }

      uint8_t buf[ 512 ];
      size_t total = 0;
      bool ok = true;
      int n;
      while ( ( n = src.read( buf, sizeof( buf ) ) ) > 0 )
      {
         if ( dst.write( buf, n ) != static_cast<size_t>( n ) )
         {
            TVMG_ERROR( "Factory reset: short write to %s", dstPath.c_str() );
            ok = false;
            break;
         }
         total += n;
      }

      dst.close();
      src.close();

      if ( ok )
      {
         TVMG_MSG( "Factory reset: copied %s -> %s (%u bytes)", srcPath.c_str(), dstPath.c_str(), static_cast<unsigned>( total ) );
      }
      return ok;
   }

   String normalizePath( const char *name )
   {
      String p( name );
      if ( !p.startsWith( "/" ) )
      {
         p = "/" + p;
      }
      return p;
   }

#if defined(TVMG_LITTLEFS)
   void clearDirectory( fs::FS &fs, const String &dirPath )
   {
      std::vector<String> files;
      std::vector<String> dirs;

      File dir = fs.open( dirPath );
      if ( !dir || !dir.isDirectory() )
      {
         if ( dir ) dir.close();
         return;
      }

      while ( true )
      {
         File entry = dir.openNextFile();
         if ( !entry )
         {
            break;
         }

         String childPath = normalizePath( entry.name() );
         if ( dirPath != "/" && !childPath.startsWith( dirPath + "/" ) )
         {
            childPath = dirPath + childPath;
         }

         if ( entry.isDirectory() )
         {
            dirs.push_back( childPath );
         }
         else
         {
            files.push_back( childPath );
         }
         entry.close();
      }
      dir.close();

      for ( const auto &f : files )
      {
         TVMG_DEBUG( "Factory reset: removing %s", f.c_str() );
         fs.remove( f );
      }

      for ( const auto &d : dirs )
      {
         clearDirectory( fs, d );
         fs.rmdir( d );
      }
   }
#endif
}

bool TVMGFileSystem::factoryReset()
{
   if ( !m_isMounted )
   {
      TVMG_ERROR( "Factory reset: primary filesystem not mounted" );
      return false;
   }

#if defined(TVMG_LITTLEFS)
   // Mount recovery read-only (never formatOnFail) and verify JSON defaults exist
   // before clearing any files from the primary partition.
   fs::LittleFSFS recoveryFS;
   const char *recMountPath = "/" TVMG_RECOVERY_PARTITION_NAME;

   if ( !recoveryFS.begin( false, recMountPath, 5, TVMG_RECOVERY_PARTITION_NAME ) )
   {
      TVMG_ERROR( "Factory reset: failed to mount %s partition", TVMG_RECOVERY_PARTITION_NAME );
      return false;
   }

   std::vector<String> jsonFiles;
   File recRoot = recoveryFS.open( "/" );
   if ( recRoot && recRoot.isDirectory() )
   {
      while ( true )
      {
         File entry = recRoot.openNextFile();
         if ( !entry )
         {
            break;
         }

         if ( !entry.isDirectory() )
         {
            String path = normalizePath( entry.name() );
            if ( path.endsWith( ".json" ) )
            {
               jsonFiles.push_back( path );
            }
         }
         entry.close();
      }
   }
   if ( recRoot ) recRoot.close();

   if ( jsonFiles.empty() )
   {
      TVMG_ERROR( "Factory reset: no .json defaults found in %s partition", TVMG_RECOVERY_PARTITION_NAME );
      recoveryFS.end();
      return false;
   }

   TVMG_MSG( "Factory reset: clearing %s partition and restoring %u JSON files from %s",
             TVMG_PARTITION_NAME, static_cast<unsigned>( jsonFiles.size() ), TVMG_RECOVERY_PARTITION_NAME );

   clearDirectory( TVMG_FS_INSTANCE, "/" );

   bool allOk = true;
   for ( const auto &path : jsonFiles )
   {
      allOk &= copyFileBetweenFS( recoveryFS, path, TVMG_FS_INSTANCE, path );
   }

   recoveryFS.end();
   return allOk;

#elif defined(TVMG_SPIFFS)
   // Legacy ESP32 (SPIFFS): preserve board identity (*.hid) and JSON defaults (*.def),
   // remove all other files, then copy *.def -> *.json.
   std::vector<String> defFiles;
   std::vector<String> deleteFiles;

   File root = TVMG_FS_INSTANCE.open( "/" );
   if ( !root || !root.isDirectory() )
   {
      if ( root ) root.close();
      TVMG_ERROR( "Factory reset: failed to open SPIFFS root" );
      return false;
   }

   while ( true )
   {
      File entry = root.openNextFile();
      if ( !entry )
      {
         break;
      }

      if ( !entry.isDirectory() )
      {
         String path = normalizePath( entry.name() );
         if ( path.endsWith( ".def" ) )
         {
            defFiles.push_back( path );
         }
         else if ( !path.endsWith( ".hid" ) )
         {
            deleteFiles.push_back( path );
         }
      }
      entry.close();
   }
   root.close();

   for ( const auto &f : deleteFiles )
   {
      TVMG_DEBUG( "Factory reset: removing %s", f.c_str() );
      TVMG_FS_INSTANCE.remove( f );
   }

   bool allOk = true;
   for ( const auto &srcPath : defFiles )
   {
      String dstPath = srcPath.substring( 0, srcPath.length() - 4 ) + ".json";
      allOk &= copyFileBetweenFS( TVMG_FS_INSTANCE, srcPath, TVMG_FS_INSTANCE, dstPath );
   }

   return allOk;
#endif
}

const char* TVMGFileSystem::typeName() const
{
   return TVMG_FS_TYPE_NAME;
}

TVMGFileSystem::operator bool()
{
   bool isOk = m_isMounted && ( totalBytes() > 0 );

   if ( !isOk )
   {
      TVMG_WARN( "%s not OK", typeName() );
   }

   return isOk;
}
