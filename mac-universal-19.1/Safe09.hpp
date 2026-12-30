#pragma once
#import <objc/runtime.h>
#include <dirent.h>
#include <stdexcept>
namespace safe09 {
struct FD {
 int n=-1;
 explicit FD(int v=-1):n(v){}
 FD(const FD&)=delete;
 ~FD(){if(n>=0)close(n);}
 void reset(int v){if(n>=0)close(n);n=v;}
 int take(){int v=n;n=-1;return v;}
};
static char tag;
inline NSString* path(int fd){
 char b[PATH_MAX]={};if(fcntl(fd,F_GETPATH,b)<0)return nil;
 return [NSFileManager.defaultManager stringWithFileSystemRepresentation:b length:strlen(b)];
}
inline bool valid(NSString*s){
 if(![s isKindOfClass:NSString.class]||!s.length||s.length>1024||[s hasPrefix:@"."]||[s containsString:@"/"]||[s containsString:@":"]||[s containsString:@"\\"]||[s rangeOfCharacterFromSet:NSCharacterSet.controlCharacterSet].location!=NSNotFound)return false;
 return s.fileSystemRepresentation!=nullptr;
}
inline bool supported(NSString*s){
 return [@[@"ser",@"avi",@"png",@"tif",@"tiff",@"jpeg",@"jpg",@"fit",@"fits",@"fts",@"bmp",@"heic"] containsObject:s.pathExtension.lowercaseString];
}
inline int directory(NSFileHandle*root,NSString*rel){
 if(!root||![rel isKindOfClass:NSString.class]||rel.length>2048)return -1;
 FD d(openat(root.fileDescriptor,".",O_RDONLY|O_DIRECTORY|O_CLOEXEC));
 struct stat base{};if(fstat(d.n,&base))return -1;
 if(rel.length)for(NSString *part in [rel componentsSeparatedByString:@"/"]){
   if(!valid(part))return -1;
   d.reset(openat(d.n,part.fileSystemRepresentation,O_RDONLY|O_NOFOLLOW|O_DIRECTORY|O_CLOEXEC));
   struct stat st{};if(fstat(d.n,&st)||st.st_dev!=base.st_dev)return -1;
 }
 return d.take();
}
inline int source(NSFileHandle*root,NSString*rel,struct stat& st){
 if(![rel isKindOfClass:NSString.class]||!rel.length||rel.length>2048||!supported(rel))return -1;
 NSArray *parts=[rel componentsSeparatedByString:@"/"];for(NSString *p in parts)if(!valid(p))return -1;
 FD dir(directory(root,rel.stringByDeletingLastPathComponent));
 if(dir.n<0)return -1;
 auto name=rel.lastPathComponent.fileSystemRepresentation;
 struct stat orig{},parent{};
 if(fstat(dir.n,&parent)||fstatat(dir.n,name,&orig,AT_SYMLINK_NOFOLLOW)||!S_ISREG(orig.st_mode)||orig.st_nlink!=1||orig.st_dev!=parent.st_dev)return -1;
 FD file(openat(dir.n,name,O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK));
 if(fstat(file.n,&st)||st.st_dev!=orig.st_dev||st.st_ino!=orig.st_ino||!S_ISREG(st.st_mode)||st.st_nlink!=1)return -1;
 return file.take();
}
inline NSArray* identity(const struct stat& st){
 return @[@(st.st_dev),@(st.st_ino),@(st.st_size),@(st.st_mtimespec.tv_sec),@(st.st_mtimespec.tv_nsec)];
}
// Each sequential decoder gets an independent file position and opens only its verified descriptor.
struct Read {
 FD file;char local[64]={};NSURL *__strong original;
 explicit Read(NSURL*url):original(url){
  NSArray *cap=objc_getAssociatedObject(url,&tag);if(!cap)return;
  struct stat st{};file.reset(source(cap[0],cap[1],st));
  if(file.n<0||![identity(st) isEqual:cap[2]])throw std::runtime_error("Authorized source changed; choose again.");
  snprintf(local,sizeof local,"/dev/fd/%d",file.n);
 }
 const char *name()const{return file.n<0?original.fileSystemRepresentation:local;}
};
inline NSString *json(NSDictionary*d){
 NSData*b=[NSJSONSerialization dataWithJSONObject:d options:0 error:nil];
 return [[NSString alloc]initWithData:b encoding:NSUTF8StringEncoding];
}
}
