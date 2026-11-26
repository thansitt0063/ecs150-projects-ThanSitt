#include <iostream>
#include <string>
#include <algorithm>
#include <cstring>
#include <vector>
#include <cmath>

#include "LocalFileSystem.h"
#include "Disk.h"
#include "ufs.h"

using namespace std;

int main(int argc, char *argv[]) {
  if (argc != 2) {
    cerr << argv[0] << ": diskImageFile" << endl;
    return 1;
  }
  Disk *disk = new Disk(argv[1], UFS_BLOCK_SIZE);
  LocalFileSystem *fileSystem = new LocalFileSystem(disk);
  super_t super;
  fileSystem->readSuperBlock(&super);
  cout << "Super" << endl;
  cout << "inode_region_addr " << super.inode_region_addr << endl;
  cout << "inode_region_len " << super.inode_region_len << endl;
  cout << "num_inodes " << super.num_inodes << endl;
  cout << "data_region_addr " << super.data_region_addr << endl;
  cout << "data_region_len " << super.data_region_len << endl;
  cout << "num_data " << super.num_data << endl;
  cout << endl;
  vector<unsigned char> inodeBitmap(super.inode_bitmap_len * UFS_BLOCK_SIZE);
  fileSystem->readInodeBitmap(&super, inodeBitmap.data());
  cout << "Inode bitmap" << endl;
  for (size_t i = 0; i < ceil(super.num_inodes / 8); i++) {
    cout << (unsigned int) inodeBitmap[i] << " ";
  }
  cout << endl;
  cout << endl;
  vector<unsigned char> dataBitmap(super.data_bitmap_len * UFS_BLOCK_SIZE);
  fileSystem->readDataBitmap(&super, dataBitmap.data());
  cout << "Data bitmap" << endl;
  for (size_t i = 0; i < ceil(super.num_data / 8); i++) {
    cout << (unsigned int) dataBitmap[i] << " ";
  }
  cout << endl;
  delete disk;
  delete fileSystem;
  return 0;
}
