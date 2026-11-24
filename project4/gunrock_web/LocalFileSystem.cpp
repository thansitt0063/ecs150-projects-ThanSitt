#include <iostream>
#include <string>
#include <vector>
#include <assert.h>
#include <cstring>

#include "LocalFileSystem.h"
#include "ufs.h"

using namespace std;


LocalFileSystem::LocalFileSystem(Disk *disk) {
  this->disk = disk;
}

/* This is where it all begins */
void LocalFileSystem::readSuperBlock(super_t *super) {
  unsigned char buffer[UFS_BLOCK_SIZE];
  disk->readBlock(0, buffer);
  memcpy(super, buffer, sizeof(super_t));
}

void LocalFileSystem::readInodeBitmap(super_t *super, unsigned char *inodeBitmap) {
  unsigned char buffer[UFS_BLOCK_SIZE];
  for(int i = 0; i < super->inode_bitmap_len; i++){
    disk->readBlock(super->inode_bitmap_addr + i, buffer);
    memcpy(inodeBitmap + (i * sizeof(buffer)), buffer, sizeof(buffer));
  }
}

void LocalFileSystem::writeInodeBitmap(super_t *super, unsigned char *inodeBitmap) {

}

void LocalFileSystem::readDataBitmap(super_t *super, unsigned char *dataBitmap) {
  unsigned char buffer[UFS_BLOCK_SIZE];
  for(int i = 0; i < super->data_bitmap_len; i++){
    disk->readBlock(super->data_bitmap_addr + i, buffer);
    memcpy(dataBitmap + (i * sizeof(buffer)), buffer, sizeof(buffer));
  }
}

void LocalFileSystem::writeDataBitmap(super_t *super, unsigned char *dataBitmap) {

}

void LocalFileSystem::readInodeRegion(super_t *super, inode_t *inodes) {
  unsigned char buffer[UFS_BLOCK_SIZE];
  for(int i = 0; i < super->inode_region_len; i++){
    disk->readBlock(super->inode_region_addr + i, buffer);
    memcpy(inodes + (i * (UFS_BLOCK_SIZE / sizeof(inode_t))), buffer, sizeof(buffer));
  }
}

void LocalFileSystem::writeInodeRegion(super_t *super, inode_t *inodes) {

}

int LocalFileSystem::lookup(int parentInodeNumber, string name) {
  return 0;
}

int LocalFileSystem::stat(int inodeNumber, inode_t *inode) {
  return 0;
}

int LocalFileSystem::read(int inodeNumber, void *buffer, int size) {
  return 0;
}

int LocalFileSystem::create(int parentInodeNumber, int type, string name) {
  return 0;
}

int LocalFileSystem::write(int inodeNumber, const void *buffer, int size) {
  return 0;
}

int LocalFileSystem::unlink(int parentInodeNumber, string name) {
  return 0;
}

