// The hands of an act's people (roles 1 and 2) in the world, and its briefcase's pose: act_hands <act record> <ch100.pac>
// <camera block, 00000060> <step> -> text, for tools/dev/cash_in_case.py. Lines: H role frame bone position(3) axes(9);
// P track frame quaternion(4) position(3). Built with -I port/src/modmaker and its svrfmt/archive.cpp, jboy.cpp, pac.cpp.
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <fstream>
#include <iterator>
#include "yanm.h"
#include "svrfmt/archive.h"
#include "svrfmt/jboy.h"
using svrfmt::Bytes; using yanm::V; using yanm::Q;
Bytes rd(const char*p){std::ifstream f(p,std::ios::binary);return Bytes(std::istreambuf_iterator<char>(f),{});}
V rotv(const Q&q,V v){V u{q[0],q[1],q[2]};float w=q[3];auto c=[](V a,V b){return V{a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};};V t=c(u,v);for(auto&x:t)x*=2;V r=c(u,t);return{v[0]+w*t[0]+r[0],v[1]+w*t[1]+r[1],v[2]+w*t[2]+r[2]};}
int main(int c,char**v){ // act model.pac cam step
 yanm::Record r;if(!yanm::Read(rd(v[1]),r)){puts("no record");return 1;}
 svrfmt::Archive a;std::string e;if(!svrfmt::ArchiveOpen(rd(v[2]),a,&e)){puts(e.c_str());return 1;}
 svrfmt::Model m;for(auto&s:a.root.kids){if(!m.nodes.empty())break;svrfmt::ArchiveExpand(s);for(auto&k:s.kids)if(k.id==0){Bytes d=svrfmt::ArchiveData(k);if(svrfmt::IsJboy(d))svrfmt::JboyRead(d,m,nullptr);}}
 if(m.nodes.empty()){puts("no model");return 1;}
 std::string cam=v[3];int step=atoi(v[4]);
 auto joint=[&](const yanm::Block&b,float f,const std::string&want){std::map<std::string,const yanm::Track*>T;for(auto&t:b.tracks)T[t.name]=&t;
  int i=-1;for(size_t k=0;k<m.nodes.size();++k)if(m.nodes[k].name==want)i=k;V p{0,0,0};
  while(i>=0){auto&n=m.nodes[i];V t{n.t[0],n.t[1],n.t[2]};Q q=yanm::Euler(n.r[0],n.r[1],n.r[2]);auto it=T.find(n.name);if(it!=T.end()){bool hr=false,hp=false;Q rr{0,0,0,1};V pp{0,0,0};yanm::Sample(*it->second,f,hr,rr,hp,pp);if(hr)q=rr;if(hp)for(int k=0;k<3;++k)t[k]+=pp[k];}
   p=rotv(q,p);for(int k=0;k<3;++k)p[k]+=t[k];i=n.parent;}
  return p;};
 auto wq=[&](const yanm::Block&b,float f,const std::string&want){std::map<std::string,const yanm::Track*>T;for(auto&t:b.tracks)T[t.name]=&t;
  int i=-1;for(size_t k=0;k<m.nodes.size();++k)if(m.nodes[k].name==want)i=k;std::array<V,3> ax{V{1,0,0},V{0,1,0},V{0,0,1}};
  while(i>=0){auto&n=m.nodes[i];Q q=yanm::Euler(n.r[0],n.r[1],n.r[2]);auto it=T.find(n.name);if(it!=T.end()){bool hr=false,hp=false;Q rr{0,0,0,1};V pp{0,0,0};yanm::Sample(*it->second,f,hr,rr,hp,pp);if(hr)q=rr;}for(auto&x:ax)x=rotv(q,x);i=n.parent;}
  return ax;};
 for(auto&b:r.blocks){int y=atoi(b.name.c_str()+4);if(y!=1&&y!=2&&y!=6)continue;
  for(int f=0;f<b.frames;f+=step){ if(y==6){for(auto&t:b.tracks){bool hr=false,hp=false;Q q{0,0,0,1};V p{0,0,0};yanm::Sample(t,f,hr,q,hp,p);printf("P\t%s\t%d\t%f\t%f\t%f\t%f\t%f\t%f\t%f\n",t.name.c_str(),f,q[0],q[1],q[2],q[3],p[0],p[1],p[2]);}continue;}
   for(const char*n:{"Bip R Hand","Bip L Hand","Bip R Forearm","Bip L Forearm","Bip R UpperArm","Bip L UpperArm","Bip R Clavicle","Bip L Clavicle","R_Wrist_x2","L_Wrist_x2"}){V p=joint(b,f,n);auto a=wq(b,f,n);printf("H\t%d\t%d\t%s",y,f,n);for(auto x:p)printf("\t%.3f",x);for(auto&x:a)for(auto z:x)printf("\t%.5f",z);puts("");}}}
}
