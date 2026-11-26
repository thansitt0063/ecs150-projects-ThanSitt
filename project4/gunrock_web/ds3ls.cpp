#include <iostream>
#include <string>
#include <vector>
#include <algorithm>
#include <cstring>

#include "StringUtils.h"
#include "LocalFileSystem.h"
#include "Disk.h"
#include "ufs.h"

using namespace std;

bool compareByName(const dir_ent_t& a, const dir_ent_t& b) {
    return std::strcmp(a.name, b.name) < 0;
}

int main(int argc, char *argv[]) {
  if (argc != 3) {
    cerr << argv[0] << ": diskImageFile directory" << endl;
    cerr << "For example:" << endl;
    cerr << "    $ " << argv[0] << " tests/disk_images/a.img /a/b" << endl;
    return 1;
  }

  Disk *disk = new Disk(argv[1], UFS_BLOCK_SIZE);
  LocalFileSystem *fileSystem = new LocalFileSystem(disk);
  string directory = string(argv[2]);
  int curDir = UFS_ROOT_DIRECTORY_INODE_NUMBER;
  vector<string> splittedPath = StringUtils::split(directory, '/');
  for(size_t i = 0; i < splittedPath.size(); i++){
    int nextDir = fileSystem->lookup(curDir, splittedPath[i]);
    if(nextDir < 0){
      cerr << "Directory not found" << endl;
      delete disk;
      delete fileSystem;
      return 1;
    }
    curDir = nextDir;
  }
  inode_t inode;
  if(fileSystem->stat(curDir, &inode) < 0){
    cerr << "Directory not found" << endl;
    delete disk;
    delete fileSystem;
    return 1;
  }
  if(inode.type == UFS_DIRECTORY){
    int numOfDir = inode.size / sizeof(dir_ent_t);
    vector<dir_ent_t> entries(numOfDir);
    if(fileSystem->read(curDir, entries.data(), inode.size) < 0){
      cerr << "Directory not found" << endl;
      delete disk;
      delete fileSystem;
      return 1;
    }
    sort(entries.begin(), entries.end(), compareByName);
    for(int i = 0; i < numOfDir; i++){
      cout << entries[i].inum << "\t" << entries[i].name << endl;
    }
  }
  else{
    cout << curDir << "\t" << splittedPath.back() << endl;
  }
  delete disk;
  delete fileSystem;
  return 0;
}
