#include <iostream>
#include <string>
#include <vector>

#include <fcntl.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/uio.h>
#include <unistd.h>

#include "LocalFileSystem.h"
#include "Disk.h"
#include "ufs.h"

using namespace std;

int main(int argc, char *argv[]) {
  if (argc != 4) {
    cerr << argv[0] << ": diskImageFile src_file dst_inode" << endl;
    cerr << "For example:" << endl;
    cerr << "    $ " << argv[0] << " tests/disk_images/a.img dthread.cpp 3" << endl;
    return 1;
  }

  // Parse command line arguments
  Disk *disk = new Disk(argv[1], UFS_BLOCK_SIZE);
  LocalFileSystem *fileSystem = new LocalFileSystem(disk);
  string srcFile = string(argv[2]);
  int dstInode = stoi(argv[3]);
  int fd = open(srcFile.c_str(), O_RDONLY);
  if(fd < 0){
    cerr << "Could not open file" << endl;
    delete disk;
    delete fileSystem;
    return 1;
  }
  int fileSize = lseek(fd, 0, SEEK_END);
  lseek(fd, 0, SEEK_SET); 
  vector<unsigned char> buffer(fileSize);
  int bytesRead = read(fd, buffer.data(), fileSize);
  close(fd);
  if(bytesRead != fileSize){
    cerr << "Could not write to dst_file" << endl;
    delete disk;
    delete fileSystem;
    return 1;
  }
  int returnValFromWrite = fileSystem->write(dstInode, buffer.data(), fileSize);
  if(returnValFromWrite != fileSize){
    cerr << "Could not write to dst_file" << endl;
    delete disk;
    delete fileSystem;
    return 1;
  }
  delete disk;
  delete fileSystem;
  return 0;
}
