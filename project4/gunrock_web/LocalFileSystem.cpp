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
  inode_t parentInode;
  // if parentInodeNumber is invalid, ERROR!
  if(stat(parentInodeNumber, &parentInode) < 0){
    return -EINVALIDINODE;
  }
  // if parent inode type is not a directory, ERROR!
  if(parentInode.type != UFS_DIRECTORY){
    return -EINVALIDINODE;
  }
  if(name.length() > DIR_ENT_NAME_SIZE - 1 || name.length() == 0){
    return -EINVALIDNAME;
  }
  if(type != UFS_DIRECTORY && type != UFS_REGULAR_FILE){
    return -EINVALIDTYPE;
  }
  int alreadyThere = lookup(parentInodeNumber, name);
  if(alreadyThere >= 0){
    inode_t existing;
    if(stat(alreadyThere, &existing) < 0){
      return -EINVALIDINODE;
    }
    if(existing.type != type){
      return -EINVALIDTYPE;
    }
    return alreadyThere;
  }
  super_t super;
  readSuperBlock(&super);
  vector<unsigned char> inodeBitmap(super.inode_bitmap_len * UFS_BLOCK_SIZE);
  readInodeBitmap(&super, inodeBitmap.data());
  vector<unsigned char> dataBitmap(super.data_bitmap_len * UFS_BLOCK_SIZE);
  readDataBitmap(&super, dataBitmap.data());
  vector<inode_t> inodes(super.inode_region_len * (UFS_BLOCK_SIZE / sizeof(inode_t)));
  readInodeRegion(&super, inodes.data());
  int newInodeNumber = whereTheFirstFreeBitAt(inodeBitmap.data(), super.num_inodes);
  if(newInodeNumber < 0){
    return -ENOTENOUGHSPACE;
  }
  int entriesPerBlock = UFS_BLOCK_SIZE / sizeof(dir_ent_t);
  int parentEntries = parentInode.size / sizeof(dir_ent_t);
  bool parentNeedsNewBlock = ((parentEntries % entriesPerBlock) == 0);
  int parentBlocks = parentInode.size / UFS_BLOCK_SIZE;
  if((parentInode.size % UFS_BLOCK_SIZE) != 0){
    parentBlocks += 1;
  }
  if(parentNeedsNewBlock && parentBlocks >= DIRECT_PTRS){
    return -ENOTENOUGHSPACE;
  }
  int dataBlocksNeeded = 0;
  if(type == UFS_DIRECTORY){
    dataBlocksNeeded += 1;
  }
  if(parentNeedsNewBlock){
    dataBlocksNeeded += 1;
  }
  int freeDataBlocks = 0;
  for(int i = 0; i < super.data_region_len; i++){
    if((dataBitmap[i / 8] & (1 << (i % 8))) == 0){
      freeDataBlocks++;
    }
  }
  if(dataBlocksNeeded > freeDataBlocks){
    return -ENOTENOUGHSPACE;
  }
  bitTurnsOne(inodeBitmap.data(), newInodeNumber);
  inode_t &newInode = inodes[newInodeNumber];
  newInode.type = type;
  newInode.size = 0;
  for(int i = 0; i < DIRECT_PTRS; i++){
    newInode.direct[i] = -1;
  }
  if(type == UFS_DIRECTORY){
    int bit = whereTheFirstFreeBitAt(dataBitmap.data(), super.data_region_len);
    bitTurnsOne(dataBitmap.data(), bit);
    int dirBlock = super.data_region_addr + bit;
    newInode.size = 2 * sizeof(dir_ent_t);
    newInode.direct[0] = dirBlock;
    dir_ent_t newEntries[UFS_BLOCK_SIZE / sizeof(dir_ent_t)];
    memset(newEntries, 0, sizeof(newEntries));
    for(int i = 0; i < entriesPerBlock; i++){
      newEntries[i].inum = -1;
    }
    strcpy(newEntries[0].name, ".");
    newEntries[0].inum = newInodeNumber;
    strcpy(newEntries[1].name, "..");
    newEntries[1].inum = parentInodeNumber;
    disk->writeBlock(dirBlock, newEntries);
  }
  inode_t &parent = inodes[parentInodeNumber];
  int blockIndex = parentEntries / entriesPerBlock;
  int slot = parentEntries % entriesPerBlock;
  dir_ent_t parentEntriesBlock[UFS_BLOCK_SIZE / sizeof(dir_ent_t)];
  if(parentNeedsNewBlock){
    int bit = whereTheFirstFreeBitAt(dataBitmap.data(), super.data_region_len);
    bitTurnsOne(dataBitmap.data(), bit);
    parent.direct[blockIndex] = super.data_region_addr + bit;
    memset(parentEntriesBlock, 0, sizeof(parentEntriesBlock));
    for(int i = 0; i < entriesPerBlock; i++){
      parentEntriesBlock[i].inum = -1;
    }
  }
  else{
    disk->readBlock(parent.direct[blockIndex], parentEntriesBlock);
  }
  strcpy(parentEntriesBlock[slot].name, name.c_str());
  parentEntriesBlock[slot].inum = newInodeNumber;
  disk->writeBlock(parent.direct[blockIndex], parentEntriesBlock);
  parent.size += sizeof(dir_ent_t);

  writeInodeBitmap(&super, inodeBitmap.data());
  writeDataBitmap(&super, dataBitmap.data());
  writeInodeRegion(&super, inodes.data());
  return newInodeNumber;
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
  if(name == "." || name == ".."){
    return -EUNLINKNOTALLOWED;
  }
  inode_t parentInode;
  if(stat(parentInodeNumber, &parentInode) < 0){
    return -EINVALIDINODE;
  }
  if(parentInode.type != UFS_DIRECTORY){
    return -EINVALIDINODE;
  }
  dir_ent_t *parentEntries = (dir_ent_t *)malloc(parentInode.size);
  int numParentEntries = parentInode.size / sizeof(dir_ent_t);
  int bytesRead = read(parentInodeNumber, parentEntries, parentInode.size);
  if(bytesRead < 0){
    free(parentEntries);
    return bytesRead;
  }
  if(bytesRead != parentInode.size){
    free(parentEntries);
    return -EINVALIDSIZE;
  }
  int entryIndex = 0;
  while(entryIndex < numParentEntries && parentEntries[entryIndex].name != name){
    entryIndex++;
  }
  if(entryIndex == numParentEntries){
    free(parentEntries);
    return 0;
  }
  int childInodeNumber = parentEntries[entryIndex].inum;
  inode_t child;
  if(stat(childInodeNumber, &child) < 0){
    free(parentEntries);
    return -EINVALIDINODE;
  }
  if(child.type == UFS_DIRECTORY && child.size != 2 * sizeof(dir_ent_t)){
    free(parentEntries);
    return -EDIRNOTEMPTY;
  }
  super_t super;
  readSuperBlock(&super);
  int oldParentBlockCount = (parentInode.size + UFS_BLOCK_SIZE - 1) / UFS_BLOCK_SIZE;
  for(int i = entryIndex; i + 1 < numParentEntries; i++){
    parentEntries[i] = parentEntries[i + 1];
  }
  parentInode.size -= sizeof(dir_ent_t);
  int newParentBlockCount = (parentInode.size + UFS_BLOCK_SIZE - 1) / UFS_BLOCK_SIZE;
  int fullBlockCount = parentInode.size / UFS_BLOCK_SIZE;
  for(int i = 0; i < fullBlockCount; i++){
    disk->writeBlock(parentInode.direct[i], parentEntries + i * UFS_BLOCK_SIZE / sizeof(dir_ent_t));
  }
  int remainingBytes = parentInode.size % UFS_BLOCK_SIZE;
  if(remainingBytes > 0){
    char block[UFS_BLOCK_SIZE] = {};
    memcpy(block, parentEntries + fullBlockCount * UFS_BLOCK_SIZE / sizeof(dir_ent_t), remainingBytes);
    disk -> writeBlock(parentInode.direct[fullBlockCount],block);
  }
  free(parentEntries);
  vector<inode_t> inodes(super.inode_region_len * UFS_BLOCK_SIZE / sizeof(inode_t));
  readInodeRegion(&super, inodes.data());
  inodes[parentInodeNumber] = parentInode;
  writeInodeRegion(&super, inodes.data());
  vector<unsigned char> dataBitmap(super.data_bitmap_len * UFS_BLOCK_SIZE);
  readDataBitmap(&super, dataBitmap.data());
  if(newParentBlockCount < oldParentBlockCount){
    int bitmapindex = parentInode.direct[newParentBlockCount] - super.data_region_addr;
    dataBitmap[bitmapindex / 8] &= ~(0x1 << (bitmapindex % 8));
  }
  int childBlockCount = (child.size + UFS_BLOCK_SIZE - 1) / UFS_BLOCK_SIZE;
  for(int i = 0; i < childBlockCount; i++){
    int bitmapIndex = child.direct[i] - super.data_region_addr;
    dataBitmap[bitmapIndex / 8] &= ~(0x1 << (bitmapIndex % 8));
  }
  writeDataBitmap(&super, dataBitmap.data());
  vector<unsigned char> inodeBitmap(super.inode_bitmap_len * UFS_BLOCK_SIZE);
  readInodeBitmap(&super, inodeBitmap.data());
  inodeBitmap[childInodeNumber / 8] &= ~(0x1 << (childInodeNumber % 8));
  writeInodeBitmap(&super, inodeBitmap.data());
  return 0;
}