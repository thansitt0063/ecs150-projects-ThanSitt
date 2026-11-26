#include <iostream>
#include <string>
#include <vector>
#include <assert.h>
#include <cstring>
#include <cmath>

#include "LocalFileSystem.h"
#include "ufs.h"

using namespace std;

static int whereTheFirstFreeBitAt(const unsigned char *bitmap, int numOfTotalValidBits){
  for(int i = 0; i < numOfTotalValidBits; i++){
    if((bitmap[i / 8] & (1 << (i % 8))) == 0) {
      return i;
    }
  }
  return -1;
}

static void bitTurnsZero(unsigned char *bitmap, int n){
  bitmap[n / 8] &= ~(1U << (n % 8));

}

static void bitTurnsOne(unsigned char *bitmap, int n){
  bitmap[n / 8] |= (1 << (n % 8));
}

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
  unsigned char buffer[UFS_BLOCK_SIZE];
  for(int i = 0; i < super->inode_bitmap_len; i++){
    memcpy(buffer, inodeBitmap + (i * sizeof(buffer)), sizeof(buffer));
    disk->writeBlock(super->inode_bitmap_addr + i, buffer);
  }
}

void LocalFileSystem::readDataBitmap(super_t *super, unsigned char *dataBitmap) {
  unsigned char buffer[UFS_BLOCK_SIZE];
  for(int i = 0; i < super->data_bitmap_len; i++){
    disk->readBlock(super->data_bitmap_addr + i, buffer);
    memcpy(dataBitmap + (i * sizeof(buffer)), buffer, sizeof(buffer));
  }
}

void LocalFileSystem::writeDataBitmap(super_t *super, unsigned char *dataBitmap) {
  unsigned char buffer[UFS_BLOCK_SIZE];
  for(int i = 0; i < super->data_bitmap_len; i++){
    memcpy(buffer, dataBitmap + (i * sizeof(buffer)), sizeof(buffer));
    disk->writeBlock(super->data_bitmap_addr + i, buffer);
  }
}

void LocalFileSystem::readInodeRegion(super_t *super, inode_t *inodes) {
  unsigned char buffer[UFS_BLOCK_SIZE];
  for(int i = 0; i < super->inode_region_len; i++){
    disk->readBlock(super->inode_region_addr + i, buffer);
    memcpy(inodes + (i * (UFS_BLOCK_SIZE / sizeof(inode_t))), buffer, sizeof(buffer));
  }
}

void LocalFileSystem::writeInodeRegion(super_t *super, inode_t *inodes) {
  unsigned char buffer[UFS_BLOCK_SIZE];
  for(int i = 0; i < super->inode_region_len; i++){
    memcpy(buffer, inodes + (i * (UFS_BLOCK_SIZE / sizeof(inode_t))), sizeof(buffer));
    disk->writeBlock(super->inode_region_addr + i, buffer);
  }
}

int LocalFileSystem::lookup(int parentInodeNumber, string name) {
  inode_t inode;
  // if parentInodeNumber is invalid, ERROR!
  if(stat(parentInodeNumber, &inode) < 0){
    return -EINVALIDINODE;
  }
  // if parent inode type is not a directory, ERROR!
  if(inode.type != UFS_DIRECTORY){
    return -EINVALIDINODE;
  }
  // calculate how many disk blocks does this file occupy
  int blocks = inode.size / UFS_BLOCK_SIZE;
  if ((inode.size % UFS_BLOCK_SIZE) != 0) {
    blocks += 1;
  }
  // the size is constant so we can use an array instead of a vector here
  dir_ent_t entries[UFS_BLOCK_SIZE / sizeof(dir_ent_t)];
  int entriesPerBlock = UFS_BLOCK_SIZE / sizeof(dir_ent_t);
  int totalEntries = inode.size / sizeof(dir_ent_t);
  for(int i = 0; i < blocks; i++){
    disk->readBlock(inode.direct[i], entries);
    for(int j = 0; j < entriesPerBlock; j++){
      if(((i * entriesPerBlock) + j) >= totalEntries){
        break;
      }
      if(strcmp(entries[j].name, name.c_str()) == 0){
        return entries[j].inum;
      }
    }
  }
  return -ENOTFOUND; 
}

int LocalFileSystem::stat(int inodeNumber, inode_t *inode) {
  super_t super;
  readSuperBlock(&super);
  // check if the inodeNumber is within the range
  if(inodeNumber < 0 || inodeNumber >= super.num_inodes){
    return -EINVALIDINODE;
  }
  vector<unsigned char> inodeBitmap(super.inode_bitmap_len * UFS_BLOCK_SIZE);
  readInodeBitmap(&super, inodeBitmap.data());
  // inodeNumber / 8 is the byte
  // inodeNumber % 8 is the bit within that byte
  // & them to see if that particular bit within that particular byte is set to 1 or 0
  // if 1, good. if 0 then it means that the inode is not allocated
  if (!(inodeBitmap[inodeNumber / 8] & (1 << (inodeNumber % 8)))) {
    return -EINVALIDINODE;
  }
  // (UFS_BLOCK_SIZE / sizeof(inode_t)) gives the number of inodes in one block
  // multipling with super.inode_region_len gives the total number of inodes
  // it's like (inodes per block * number of blocks)
  vector<inode_t> inodes(super.inode_region_len * (UFS_BLOCK_SIZE / sizeof(inode_t)));
  readInodeRegion(&super, inodes.data());
  *inode = inodes[inodeNumber];
  return 0;
}

int LocalFileSystem::read(int inodeNumber, void *buffer, int size) {
  inode_t inode;
  // if inodeNumber is invalid, ERROR!
  if(stat(inodeNumber, &inode) < 0){
    return -EINVALIDINODE;
  }
  if(size < 0){
    return -EINVALIDSIZE;
  }
  // we are either going to return the number of bytes specified by user or the whole file
  int maxBytesToRead = min(size, inode.size);
  int totalBytesRead = 0;
  // calculate how many blocks we have to read
  int blocks = maxBytesToRead / UFS_BLOCK_SIZE;
  if ((maxBytesToRead % UFS_BLOCK_SIZE) != 0) {
    blocks += 1;
  }
  unsigned char block[UFS_BLOCK_SIZE];
  for(int i = 0; i < blocks; i++){
    disk->readBlock(inode.direct[i], block);
    int bytesLeftToRead = maxBytesToRead - totalBytesRead;
    int actualBytesLeftToRead = min(bytesLeftToRead, UFS_BLOCK_SIZE);
    memcpy((unsigned char *) buffer + totalBytesRead, block, actualBytesLeftToRead);
    totalBytesRead += actualBytesLeftToRead;
  }
  return totalBytesRead;
}

int LocalFileSystem::create(int parentInodeNumber, int type, string name) {
  return 0;
}

int LocalFileSystem::write(int inodeNumber, const void *buffer, int size) {
  inode_t inode;
  if (stat(inodeNumber, &inode) < 0){
    return -EINVALIDINODE;
  }
  if (inode.type != UFS_REGULAR_FILE){
    return -EINVALIDTYPE;
  }
  if (size < 0 || size > MAX_FILE_SIZE){
    return -EINVALIDSIZE;
  }
  super_t super;
  readSuperBlock(&super);
  vector<unsigned char> dataBitmap(super.data_bitmap_len * UFS_BLOCK_SIZE);
  readDataBitmap(&super, dataBitmap.data());
  vector<inode_t> inodes(super.inode_region_len * (UFS_BLOCK_SIZE / sizeof(inode_t)));
  readInodeRegion(&super, inodes.data());
  int blocksFileOccupied = inode.size / UFS_BLOCK_SIZE;
  if((inode.size % UFS_BLOCK_SIZE) != 0){
    blocksFileOccupied += 1;
  }
  int blocksFileNeeds = size / UFS_BLOCK_SIZE;
  if((size % UFS_BLOCK_SIZE) != 0){
    blocksFileNeeds += 1;
  }
  int freeBlocksWeHave = 0;
  for(int i = 0; i < super.data_region_len; i++){
    if((dataBitmap[i / 8] & (1 << (i % 8))) == 0){
      freeBlocksWeHave++;
    }
  }
  int blocksFileGets = 0;
  int bytesWritten = 0;
  if(blocksFileNeeds > blocksFileOccupied + freeBlocksWeHave){
    blocksFileGets = blocksFileOccupied + freeBlocksWeHave;
    bytesWritten = (blocksFileOccupied + freeBlocksWeHave) * UFS_BLOCK_SIZE;
  }
  else{
    blocksFileGets = blocksFileNeeds;
    bytesWritten = size;
  }
  if(blocksFileGets > blocksFileOccupied){
    for(int i = blocksFileOccupied; i < blocksFileGets; i++){
      int firstFreeBit = whereTheFirstFreeBitAt(dataBitmap.data(), super.data_region_len);
      bitTurnsOne(dataBitmap.data(), firstFreeBit);
      inodes[inodeNumber].direct[i] = super.data_region_addr + firstFreeBit;
    }
  }
  else if(blocksFileGets < blocksFileOccupied){
    for(int i = blocksFileGets; i < blocksFileOccupied; i++){
    int diskBlock = inodes[inodeNumber].direct[i];
    int bitIndex = diskBlock - super.data_region_addr;
    bitTurnsZero(dataBitmap.data(), bitIndex);
    inodes[inodeNumber].direct[i] = -1;
    }
  }
  int bytesCopied = 0;
  for (int i = 0; i < blocksFileGets; i++) {
    unsigned char block[UFS_BLOCK_SIZE];
    memset(block, 0, sizeof(block));
    int bytesToWrite = min(bytesWritten - bytesCopied, UFS_BLOCK_SIZE);   // full block, or the leftover
    memcpy(block, (const unsigned char *) buffer + bytesCopied, bytesToWrite);
    disk->writeBlock(inodes[inodeNumber].direct[i], block);
    bytesCopied += bytesToWrite;
  }
  inodes[inodeNumber].size = bytesWritten;
  writeDataBitmap(&super, dataBitmap.data());
  writeInodeRegion(&super, inodes.data());
  return bytesWritten;
}

int LocalFileSystem::unlink(int parentInodeNumber, string name) {
  return 0;
}

