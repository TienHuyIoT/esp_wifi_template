#include <FS.h>
#include <new>
#include "esp_task_wdt.h"
#include "THIoT_ESPConfig.h"
#include "THIoT_ESPFSHandle.h"
#include "THIoT_ESPWatchDogTimer.h"
#include "THIoT_ESPTimeSystem.h" 
#include "THIoT_ESPMessageList.h"
#include "THIoT_ESPLogTrace.h"
#include "THIoT_PFSerialTrace.h"
#if (defined SD_SPI_INTERFACE) && (SD_SPI_INTERFACE == 1)
#include <SD.h>
#include <SPI.h>
#endif

/* Private typedef -----------------------------------------------------------*/

/* Private define ------------------------------------------------------------*/

/* Private macro -------------------------------------------------------------*/
#define FS_HANDLE_CONSOLE(...)      //CONSOLE_LOGI(__VA_ARGS__)
#define FS_HANDLE_TAG_CONSOLE(...)  //CONSOLE_TAG_LOGI("[FS_HANDLE]", __VA_ARGS__)
#define FS_HANDLE_TAG_LOG(...)      FS_TAG_LOGI("[FS_HANDLE]", __VA_ARGS__)

#define _list_handle_take(x)     do{if ((x) != NULL) {xSemaphoreTakeRecursive((x), portMAX_DELAY);}}while(0)
#define _list_handle_give(x)     do{if ((x) != NULL) {xSemaphoreGiveRecursive((x));}}while(0)
#define _list_handle_delete(x)   do{if ((x) != NULL) {vSemaphoreDelete((x)); (x) = NULL;}}while(0)
#define _list_handle_init(x)     do{if ((x) == NULL) {(x) = xSemaphoreCreateRecursiveMutex();}}while(0)
#define _list_handle_isnull_asset(x)   (NULL == (x))

const char FS_HANDLE_TAG_MUTEX[] PROGMEM = "[FS_HANDLE]";

ESPFSHandle::ESPFSHandle(/* args */) {}

ESPFSHandle::~ESPFSHandle() {}

bool ESPFSHandle::copy(FS *fs_src, String path_src, String path_des, FS *fs_des) {
  /* H4: this was a stub that returned true while doing nothing.  No caller exists
   * (verified 2026-10-09), so report the truth until a real implementation lands. */
  (void)fs_src; (void)path_src; (void)path_des; (void)fs_des;
  wdt_reset();
  return false;
}

bool ESPFSHandle::isInhibited(FS *fs, String path) {
  if (((&NAND_FS_SYSTEM != fs) && (path.length() <= 5)) ||   // SD card: /2024, /2025
      ((&NAND_FS_SYSTEM == fs) && (path.length() <= 2)) || // NAND memory
      (path.indexOf("System Volume Information") != -1) || // SD card info
      (path.indexOf("CONFIG") != -1)                       // Internal memory
  )
  {
    FS_HANDLE_TAG_CONSOLE("Inhibited path %s", path.c_str());
    return true;
  }
  return false;
}

bool ESPFSHandle::cleanUp(FS &fs, uint64_t sLimit) {
  wdt_reset();
  /* nothrow: the build has exceptions enabled, so a plain new would terminate the firmware
   * on a boot-time OOM instead of degrading (LOW-2). */
  ESPMessageList *dirHandler = new (std::nothrow) ESPMessageList(FS_HANDLE_TAG_MUTEX);
  if (dirHandler == nullptr) {
    FS_HANDLE_TAG_LOG("cleanUp: no memory for the directory list");
    return false;
  }
  listDir(fs, "/", 0, dirHandler, sLimit);
  bool allDeleted = true;
  while (dirHandler->available()) {
    wdt_reset();
    /* C7c: the removed esp_task_wdt_reset() here was a no-op - cleanUp() runs from
     * loopTask, which is not subscribed to the TWDT (IDF 4.4 returns ESP_ERR_NOT_FOUND
     * for an unsubscribed caller).  wdt_reset() above feeds ESPWdt (project watchdog). */

    size_t item_size;
    char *item = (char *)dirHandler->bufferReceive(&item_size);
    if (item) {
      if (!isInhibited(&fs, item)) {
        /* H4: surface per-entry failures instead of always reporting success. */
        if (!deleteRecursive(&fs, item)) {
          FS_HANDLE_TAG_LOG("cleanUp: could not remove %s", item);
          allDeleted = false;
        }
      }
      dirHandler->bufferReturnItem();
    }
  }
  delete dirHandler;
  return allDeleted;
}

boolean ESPFSHandle::backup2Folder(FS &fs, String path, String *createdName) {
  if (path == "/") return false;
  if (!path.startsWith("/")) return false;
  if (path.endsWith("/")) { path.remove(path.length() - 1); }

  if(!(fs.exists(path))) {
      return false;
  }

  File file = fs.open(path, "r");
  if (!file) {
    return false;
  }
  
  bool isDir = file.isDirectory();
  file.close();
  if (isDir) return false;

  int index = path.lastIndexOf('/');
  index++; /* pass '/' */

  String fileName = path.substring(index);    /* Without prefix '/' look likes log.csv*/

  if (fileName.startsWith("BK_")) {
    // reject backup with prefix BK_
    return false;
  }
  
  if (fileName.startsWith("DEL_")) {
    // reject backup with prefix DEL_
    return false;
  }

  String folderPath;
  String timeName;
  String fsName = (&NAND_FS_SYSTEM != &fs) ? "SDFS" : "LITTLEFS";
  if (fsName == "SDFS") {
    int dot = path.lastIndexOf('.');
    folderPath = path.substring(0, dot); /* Without '.' */
    timeName = "/BK_";
    timeName += String(ESPTime.yymmddGet());
    timeName += "_";
    timeName += ESPTime.hhMMssToStr();
    timeName += '_';
    timeName += fileName;
  } else {
    folderPath = "/BACKUP";
    timeName = "/";
    timeName += ESPTime.hhMMssToStr();
    timeName += '_';
    timeName += fileName;
  }

  FS_HANDLE_TAG_CONSOLE("Folder path = %s", folderPath.c_str());
  if(!(fs.exists(folderPath))) {
      FS_HANDLE_TAG_CONSOLE("mkdir %s", folderPath.c_str());
      /* H4: the old code ignored mkdir() and later reported only a generic rename
       * failure.  The rename below is the real gate; report the cause when it fails. */
      if (!fs.mkdir(folderPath) && !fs.exists(folderPath)) {
        FS_HANDLE_TAG_LOG("mkdir %s FAILED - rename will likely fail", folderPath.c_str());
      }
  }
  
  if (!mutexFileList.take(path.c_str(), LINKED_LIST_FILE_MUTEX_TIMEOUT_1S, FS_HANDLE_TAG_MUTEX)) { // locked file
    return false;
  }

  String timePath = folderPath + timeName;
  /* The backup name only carries the time of day: two rotations inside the same second,
   * or an unsynchronised clock (000000_...), produce the same target name. LittleFS
   * rejects a rename onto an existing file, which used to leave the active log growing
   * without ever rotating, so drop that older backup first. */
  if (fs.exists(timePath)) {
    if (!fs.remove(timePath)) {
      FS_HANDLE_TAG_LOG("%s cannot remove old backup %s", fsName.c_str(), timePath.c_str());
    }
  }
  bool status = fs.rename(path, timePath);
  // fs.remove(path); // Make sure current path is deleted

  mutexFileList.give(path.c_str(), FS_HANDLE_TAG_MUTEX);

  if (status) {
    FS_HANDLE_TAG_LOG("%s Backup succeed file %s to %s", fsName.c_str(), path.c_str(), timePath.c_str());
    if (createdName) {
      *createdName = timeName;                       /* e.g. "/223334_ESP_LOG.TXT" */
      if (createdName->startsWith("/")) { createdName->remove(0, 1); }
    }
  } else {
    FS_HANDLE_TAG_LOG("%s Fail to backup file %s to %s", fsName.c_str(), path.c_str(), timePath.c_str());
  }
  /* H4: a fixed delay(100) "to give time to the filesystem" is replaced by a bounded
   * confirmation - runs in the caller's task (trace/console/coredump), never async_tcp. */
  if (status) {
    for (uint8_t retry = 0; (retry < 3U) && fs.exists(path); ++retry) {
      vTaskDelay(pdMS_TO_TICKS(10));
    }
    if (fs.exists(path)) {
      FS_HANDLE_TAG_LOG("%s Backup rename not visible yet: %s", fsName.c_str(), path.c_str());
    }
  }
  return status;
}

/* Keep at most [keep] backups of the target [path], deleting the oldest one first.
 * On the internal FS the order comes from /.IDX_<name> (see pruneByIndex), because a
 * backup name only carries the time of day; the SD branch and the fallback path sort by
 * name (BK_<date>_<time>_<name>), which is chronological there. This is what keeps the
 * file system from being filled by log backups. */
/* Prune using the creation order stored in the index (defined at the end of this file). */
static int pruneByIndex(FS &fs, const String &folder, const String &suffix,
                        const String &target, uint8_t keep, const String &newest);

/* Index file that keeps the backup creation order of one target file, for example
 * "/ESP_LOG.TXT" -> "/.IDX_ESP_LOG.TXT". It lives outside the backup folder, so the
 * folder scan (suffix match) never sees it. */
static String pruneIndexPath(const String &target) {
  const int slash = target.lastIndexOf("/");
  const String base = (slash >= 0) ? target.substring(slash + 1) : target;
  return String("/.IDX_") + base;
}

int ESPFSHandle::pruneBackup(FS &fs, const char *path, uint8_t keep, const char *newestName)
{
  if ((path == NULL) || (path[0] == '\0')) {
    return -1;
  }

  /* Same naming/folder rule as backup2Folder(): the SD branch produces
   * <path-without-ext>/BK_<date>_<time>_<name>, the internal (LittleFS) branch
   * produces /BACKUP/<hhmmss>_<name> - note there is NO "BK_" prefix there. */
  String src(path);
  String folder;
  String suffix;
  const bool isSd = (&NAND_FS_SYSTEM != &fs);
  if (isSd) {
    const int dot = src.lastIndexOf('.');
    folder = (dot > 0) ? src.substring(0, dot) : src; /* /LOG_TRACE, /ESP_LOG ... */
    suffix = "BK_";
  } else {
    folder = "/BACKUP";
    const int slash = src.lastIndexOf('/');
    suffix = "_";
    suffix += (slash >= 0) ? src.substring(slash + 1) : src; /* _ESP_LOG.TXT */
  }

  /* Internal FS: the backup name only carries the time of day, so the creation order is
   * taken from the index file instead of being guessed from the name. */
  if (!isSd && (newestName != NULL) && (newestName[0] != '\0')) {
    const int byIndex = pruneByIndex(fs, folder, suffix, src, keep, String(newestName));
    if (byIndex >= 0) {
      return byIndex;
    }
    FS_HANDLE_TAG_LOG("pruneBackup: no usable index for %s, fall back to name order", path);
  }

  File dir = fs.open(folder);
  if (!dir || !dir.isDirectory()) {
    if (dir) { dir.close(); }
    return -1;
  }

  const uint8_t MAX_TRACK = 32;
  String names[MAX_TRACK];
  uint8_t count = 0;

  File entry = dir.openNextFile();
  while (entry) {
    if (!entry.isDirectory()) {
      String base = entry.name();                 /* core 1.0.6: File::name() only, no path() */
      const int slash = base.lastIndexOf('/');
      if (slash >= 0) { base = base.substring(slash + 1); }
      const bool match = isSd ? base.startsWith(suffix) : base.endsWith(suffix);
      if (match && (count < MAX_TRACK)) {
        names[count++] = folder + "/" + base;
      }
    }
    entry.close();
    entry = dir.openNextFile();
  }
  dir.close();

  int deleted = 0;
  while (count > keep) {
    uint8_t oldest = 0;
    for (uint8_t i = 1; i < count; ++i) {
      if (names[i].compareTo(names[oldest]) < 0) { oldest = i; }
    }
    if (!fs.remove(names[oldest])) {
      FS_HANDLE_TAG_LOG("pruneBackup: remove %s FAILED", names[oldest].c_str());
      break; /* do not loop forever when the FS refuses the delete */
    }
    FS_HANDLE_TAG_LOG("pruneBackup: removed %s", names[oldest].c_str());
    ++deleted;
    for (uint8_t i = oldest; (i + 1) < count; ++i) { names[i] = names[i + 1]; }
    --count;
  }
  return deleted;
}


void ESPFSHandle::listDir(FS &fs,
                          const char *dirname,
                          uint8_t levels,
                          ESPMessageList *mList,
                          uint64_t sLimit)
{
  FS_HANDLE_TAG_CONSOLE("Listing directory: %s", dirname);
  File root = fs.open(dirname, "r");

  if (!root) {
    FS_HANDLE_TAG_CONSOLE("Failed to open directory");
    return;
  }

  if (!root.isDirectory()) {
    FS_HANDLE_TAG_CONSOLE("Not a directory");
    root.close();
    return;
  }

  File file = root.openNextFile();
  while (file) {
    if (file.isDirectory()) {
      FS_HANDLE_CONSOLE("  DIR : %s", file.name());
      if (mList) {
        /* W3x: rebuild the absolute child path from base name + walked directory
         * (this FS reports base names only); feeds the later remove()/rmdir(). */
        String child = file.name();
        {
          const char *childBase = strrchr(child.c_str(), '/');
          childBase = childBase ? (childBase + 1) : child.c_str();
          child = (String(dirname) == "/") ? (String("/") + childBase) : (String(dirname) + "/" + childBase);
        }
        /* ML5: a refused enqueue used to be invisible - the entry then never reached
         * cleanUp().  Report it instead of silently dropping the directory. */
        if (!mList->bufferSend(child.c_str())) {
          FS_HANDLE_TAG_LOG("List full or 0 length, skip %s", child.c_str());
        }
      }
      time_t t = file.getLastWrite();
      struct tm *tmstruct = localtime(&t);
      FS_HANDLE_TAG_CONSOLE("  LAST WRITE: %d-%02d-%02d %02d:%02d:%02d", (tmstruct->tm_year) + 1900, (tmstruct->tm_mon) + 1, tmstruct->tm_mday, tmstruct->tm_hour, tmstruct->tm_min, tmstruct->tm_sec);
      if (levels) {
        /* Keep mList and sLimit: the recursive call used to drop both, so a deeper walk
         * silently collected nothing. */
        listDir(fs, file.name(), levels - 1, mList, sLimit);
      }
    }
    else
    {
      FS_HANDLE_CONSOLE("  FILE: %s  SIZE: %u", file.name(), file.size());
      if (mList && file.size() >= sLimit) {
        /* W3x: same reconstruction as the directory branch above. */
        String child = file.name();
        {
          const char *childBase = strrchr(child.c_str(), '/');
          childBase = childBase ? (childBase + 1) : child.c_str();
          child = (String(dirname) == "/") ? (String("/") + childBase) : (String(dirname) + "/" + childBase);
        }
        if (!mList->bufferSend(child.c_str())) {
          FS_HANDLE_TAG_LOG("List full, skip %s", child.c_str());
        }
      }
      time_t t = file.getLastWrite();
      struct tm *tmstruct = localtime(&t);
      FS_HANDLE_TAG_CONSOLE("  LAST WRITE: %d-%02d-%02d %02d:%02d:%02d", (tmstruct->tm_year) + 1900, (tmstruct->tm_mon) + 1, tmstruct->tm_mday, tmstruct->tm_hour, tmstruct->tm_min, tmstruct->tm_sec);
    }
    file.close();
    file = root.openNextFile();
  }
  root.close();
}


/*
   Delete the file or folder designed by the given path.
   If it's a file, delete it.
   If it's a folder, delete all nested contents first then the folder itself

   IMPORTANT NOTE: using recursion is generally not recommended on embedded devices and can lead to crashes (stack overflow errors).
   This use is just for demonstration purpose, and FSBrowser might crash in case of deeply nested filesystems.
   Please don't do this on a production system.
*/
bool ESPFSHandle::deleteRecursive(FS *fs, String path) {
  FS_HANDLE_TAG_CONSOLE("Delete path %s", path.c_str());
  if (path.isEmpty() || path == "/") return false;

  if(!(fs->exists(path))) {
    FS_HANDLE_TAG_CONSOLE("Path is not exist");
    return false;
  }

  File file = fs->open(path, "r");
  if (!file) {
    FS_HANDLE_TAG_CONSOLE("File %s can't open", path.c_str());
    return false;
  }
  bool isDir = file.isDirectory();
  file.close();

  // If it's a plain file, delete it
  if (!isDir) {
    if (!mutexFileList.take(path.c_str(), LINKED_LIST_FILE_MUTEX_TIMEOUT_1S, FS_HANDLE_TAG_MUTEX)) { // locked file
      return false;
    }
    /* H4: report the real remove() result - the old code returned true even on failure. */
    bool removed = fs->remove(path);
    mutexFileList.give(path.c_str(), FS_HANDLE_TAG_MUTEX);
    if (!removed) {
      FS_HANDLE_TAG_LOG("Delete file %s FAILED", path.c_str());
    }
    return removed;
  }

  // Otherwise delete its contents first
  bool allChildrenRemoved = true;
#ifdef ESP32
  File dir = fs->open(path);
  if (!dir) {
    FS_HANDLE_TAG_CONSOLE("Dir %s can't open", path.c_str());
    return false;
  }
  File entry = dir.openNextFile();
  while (entry) { 
    /* C7c: the removed esp_task_wdt_reset() here was a no-op (callers run in loopTask,
     * which is not TWDT-subscribed); wdt_reset() keeps the project watchdog fed. */
    wdt_reset();
    String name = entry.name();
    /* W3x: this FS reports child names as base names ("/test.txt", no parent prefix) -
     * rebuild the absolute path from the walked directory. */
    const char *entryName = entry.name();
    const char *entryBase = strrchr(entryName, '/');
    entryBase = entryBase ? (entryBase + 1) : entryName;
    name = (path == "/") ? (String("/") + entryBase) : (path + "/" + entryBase);
    isDir = entry.isDirectory();
    entry.close();
    if (isDir) {
      /* H4: a nested failure must reach the caller, not only the console. */
      if (!deleteRecursive(fs, name)) { allChildrenRemoved = false; }
    }
    else {
      /* ML5: one busy file must not abort the whole walk.  Report why it was skipped and
       * carry on with the remaining entries instead of leaving them undeleted. */
      mutex_status_t lockReason = MUTEX_STATUS_OK;
      bool isLock = mutexFileList.takeEx(name.c_str(), LINKED_LIST_FILE_MUTEX_TIMEOUT_1S,
                                         FS_HANDLE_TAG_MUTEX, &lockReason);
      if (!isLock) {
        FS_HANDLE_TAG_LOG("Skip locked %s (%s)", name.c_str(), mutexStatusToString(lockReason));
        allChildrenRemoved = false;
      } else {
        /* H4: check remove() instead of assuming success. */
        if (!fs->remove(name)) {
          FS_HANDLE_TAG_LOG("Remove %s FAILED", name.c_str());
          allChildrenRemoved = false;
        }
        mutexFileList.give(name.c_str(), FS_HANDLE_TAG_MUTEX);
      }
    }
    entry = dir.openNextFile();  
  }
  dir.close();
#else
  Dir dir = fs->openDir(path);
  while (dir.next()) { deleteRecursive(path + '/' + dir.fileName()); }
#endif

  // Then delete the folder itself
  bool status = fs->rmdir(path);
  if (!status) {
    /* H4: this line used to reference a non-existent member (`_fsName`) and compiled only
     * because FS_HANDLE_TAG_CONSOLE is an empty macro.  Derive the name like
     * backup2Folder() does and use an always-on log for a real failure. */
    const char *fsName = (&NAND_FS_SYSTEM != fs) ? "SDFS" : "LITTLEFS";
    FS_HANDLE_TAG_LOG("Delete folder %s ERROR (%s)", path.c_str(), fsName);
  }
  return status && allChildrenRemoved;
}

ESPFSHandle FSHandle;

/* Prune by the creation order recorded in the index file: the backup name only carries
 * the time of day, so it cannot be ordered across midnight or with a bad clock.
 * Files present in the folder but absent from the index are leftovers written before
 * the index existed, so they count as the oldest. -1 = index unusable (caller falls
 * back to the name based rule). */
static int pruneByIndex(FS &fs, const String &folder, const String &suffix,
                        const String &target, uint8_t keep, const String &newest) {
  const String idxPath = pruneIndexPath(target);
  const uint8_t MAX_TRACK = 16;
  String known[MAX_TRACK];
  uint8_t knownCount = 0;
  /* A missing index only means "no creation order recorded yet": the folder scan below
   * then treats every existing backup as a leftover (oldest) and the index is written at
   * the end of this call, so the first rotation bootstraps it. */
  File idx = fs.open(idxPath, "r");
  while (idx && idx.available() && (knownCount < MAX_TRACK)) {
    String line = idx.readStringUntil('\n');
    line.trim();
    if (line.length()) { known[knownCount++] = line; }
  }
  if (idx) { idx.close(); }

  /* Existing backups: index entries keep their order, unknown leftovers go first. */
  String unknown[MAX_TRACK];
  uint8_t unknownCount = 0;
  File dir = fs.open(folder);
  if (!dir || !dir.isDirectory()) {
    if (dir) { dir.close(); }
    return -1;
  }
  File entry = dir.openNextFile();
  while (entry) {
    if (!entry.isDirectory()) {
      String base = entry.name();
      const int slash = base.lastIndexOf('/');
      if (slash >= 0) { base = base.substring(slash + 1); }
      if (base.endsWith(suffix) && (unknownCount < MAX_TRACK)) {
        bool inIndex = false;
        for (uint8_t i = 0; i < knownCount; ++i) {
          if (known[i] == base) { inIndex = true; break; }
        }
        if (!inIndex) { unknown[unknownCount++] = base; }
      }
    }
    entry.close();
    entry = dir.openNextFile();
  }
  dir.close();

  /* Unknown leftovers have no recorded order: sort them by name (chronological while the
   * names stay inside one day) so the bootstrap below is deterministic. */
  for (uint8_t i = 1; i < unknownCount; ++i) {
    String key = unknown[i];
    uint8_t j = i;
    while ((j > 0) && (unknown[j - 1].compareTo(key) > 0)) {
      unknown[j] = unknown[j - 1];
      --j;
    }
    unknown[j] = key;
  }

  /* Order: unknown (oldest) -> known (oldest..newest) -> the backup just created. */
  String order[MAX_TRACK * 2];
  uint8_t count = 0;
  for (uint8_t i = 0; (i < unknownCount) && (count < (MAX_TRACK * 2)); ++i) { order[count++] = unknown[i]; }
  for (uint8_t i = 0; (i < knownCount) && (count < (MAX_TRACK * 2)); ++i) {
    if (fs.exists(folder + "/" + known[i])) { order[count++] = known[i]; }
  }
  /* The backup just created is the newest by definition: drop any earlier occurrence and
   * append it at the end, so the prune below can never delete it. */
  if (newest.length()) {
    uint8_t w = 0;
    for (uint8_t i = 0; i < count; ++i) {
      if (order[i] != newest) { order[w++] = order[i]; }
    }
    count = w;
    if (count < (MAX_TRACK * 2)) { order[count++] = newest; }
  }

  int deleted = 0;
  uint8_t first = 0;
  while (count > keep) {
    const String victim = folder + "/" + order[first];
    if (fs.remove(victim)) {
      FS_HANDLE_TAG_LOG("pruneIndex: removed %s", victim.c_str());
      ++deleted;
    } else {
      FS_HANDLE_TAG_LOG("pruneIndex: remove %s FAILED", victim.c_str());
    }
    ++first;
    --count;
  }

  File out = fs.open(idxPath, "w");
  if (out) {
    for (uint8_t i = first; i < (first + count); ++i) { out.println(order[i]); }
    out.close();
  } else {
    FS_HANDLE_TAG_LOG("pruneIndex: cannot rewrite %s", idxPath.c_str());
  }
  return deleted;
}

