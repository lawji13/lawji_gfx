#ifndef UTIL_H
#define UTIL_H

#include <stddef.h>

typedef struct FileInfo
{
  char *content;
  size_t size;

}FileInfo;

FileInfo get_file_info(const char *file_path);
#endif // UTIL_H
