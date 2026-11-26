#include <iostream>
#include <string>
#include <algorithm>
#include <cstring>
#include <vector>

#include "LocalFileSystem.h"
#include "Disk.h"
#include "ufs.h"

using namespace std;


int main(int argc, char *argv[]) {
  if (argc != 3) {
    cerr << argv[0] << ": diskImageFile inodeNumber" << endl;
    return 1;
  }
  Disk *disk = new Disk(argv[1], UFS_BLOCK_SIZE);
  LocalFileSystem *fileSystem = new LocalFileSystem(disk);
  int inodeNumber = stoi(argv[2]);
  inode_t inode;
  if(fileSystem->stat(inodeNumber, &inode) < 0){
    cerr << "Error reading file" << endl;
    delete disk;
    delete fileSystem;
    return 1;
  }
  if (inode.type == UFS_DIRECTORY){
    cerr << "Error reading file" << endl;
    delete disk;
    delete fileSystem;
    return 1;
  }
  cout << "File blocks" << endl;
  int blocks = inode.size / UFS_BLOCK_SIZE;
  if ((inode.size % UFS_BLOCK_SIZE) != 0) {
    blocks += 1;
  }
  for (int i = 0; i < blocks; i++) {
    cout << inode.direct[i] << endl;
  }
  cout << endl;
  cout << "File data" << endl;
  vector<unsigned char> dataBuffer(inode.size + 1);
  int bytesRead = fileSystem->read(inodeNumber, dataBuffer.data(), inode.size);
  if(bytesRead < 0){
    cerr << "Error reading file" << endl;
    delete disk;
    delete fileSystem;
    return 1;
  }
  dataBuffer[bytesRead] = '\0';
  cout << dataBuffer.data();
  delete disk;
  delete fileSystem;
  return 0;
}
