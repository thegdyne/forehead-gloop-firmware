// Spike: runs a Gloop .bin on an imitation of the Daisy Seed. Not for the repo.
#include <signal.h>
#include <unistd.h>
#include <unicorn/unicorn.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <cmath>
#include <vector>
#include <map>
#include <string>
#include <chrono>
using namespace std; typedef uint32_t u32; typedef uint8_t u8; typedef uint64_t u64;
#define A0 0x40000000u
static uc_engine* uc; static map<u32,u32> R; static bool trace; static map<u32,u64> seen;
static double now=0; /* s */ static double tick2=0; static u64 ran=0, isrRan=0, mainRan=0; static int depth=0;
static u32 in[8]; // GPIO inputs
static float pots[8]={0,0,0,0,0,0,0,0}; // by mux input
static u8 page=0,col=0,ram[8][132]; static u64 frames=0; static string spiCmds;
static u8 pend[256],en[256],prio[256]; static u32 vtor=0x08000000; static bool pendST=false; static bool sysOn=false;
static vector<float> outL,outR; static vector<float> inp; static size_t ip=0;
static u64 blocks=0; static bool budgetStop=false; static u64 stopAt=0;
static u32 rd(u32 a){u32 v=0;uc_mem_read(uc,a,&v,4);return v;}
static u32 reg(int r){u32 v=0;uc_reg_read(uc,r,&v);return v;}
static u32& X(u32 a){return R[a&~3u];}
// ---- DMA
static const u32 D[2]={0x40020000,0x40020400};
static int irqOf(int s){static const int q[16]={11,12,13,14,15,16,17,47,56,57,58,59,60,68,69,70};return q[s];}
static u32 flags[16]; // bits: 0 FE,2 DME,3 TE,4 HT,5 TC
static u32 n0[16]; // items at start
static bool on(int s){return X(D[s/8]+0x10+0x18*(s%8))&1;}
static u32 S(int s,int o){return X(D[s/8]+0x10+0x18*(s%8)+o);}
static u32 req(int s){return X(0x40020800+4*s)&0x7f;}
static void raise(int s,int f){flags[s]|=1u<<f;u32 cr=S(s,0);if((f==4&&cr&8)||(f==5&&cr&16))pend[irqOf(s)]=1;}
static void oled(u8 b){bool dc=X(0x58020814)>>12&1; // PC12
 if(dc){int c=col-2;if(page<8&&col<132)ram[page][col]=b;(void)c;if(col<131)col++;if(page==7&&col>=130)frames++;}
 else{ if(b>=0xB0&&b<0xB8)page=b&7;else if(b<0x10)col=(col&0xF0)|b;else if(b<0x18)col=(col&15)|((b&7)<<4);}}
static int mux(){u32 a=X(0x58020014),b=X(0x58020414),c=X(0x58020814);return (a>>7&1)|((b>>1&1)<<1)|((c>>1&1)<<2);}
static void dmaStart(int s){n0[s]=S(s,4);u32 r=req(s);
 if(r==38){u32 m=S(s,12);for(u32 i=0;i<n0[s];i++){u8 b=0;uc_mem_read(uc,m+i,&b,1);oled(b);}X(D[s/8]+0x10+0x18*(s%8)+4)=0;X(D[s/8]+0x10+0x18*(s%8))&=~1u;raise(s,4);raise(s,5);X(0x40013014)|=8;}
}
static bool adcRun=false;static double adcAt=0;
static u64 rdCount=0;
static u64 rcb(uc_engine*,u64 o,unsigned sz,void*u){u32 a=A0+(u32)(uintptr_t)u+(u32)o,w=a&~3u,v;if(trace)seen[w]++;
 auto it=R.find(w);v=it==R.end()?0:it->second;
 switch(w){
 case 0x58024400:{u32 r=0;const int b[][2]={{0,2},{7,8},{12,13},{16,17},{24,25},{26,27},{28,29}};for(auto&q:b){v&=~(1u<<q[1]);if(v>>q[0]&1)r|=1u<<q[1];}v|=r|(1<<14)|(1<<15);break;}
 case 0x58024410:v=(v&~0x38u)|((v&7)<<3);break;
 case 0x58024470:v|=(v&1)<<1;break; case 0x58024474:v|=(v&1)<<1;break;
 case 0x58024804:v|=1<<13;break; case 0x58024818:v|=1<<13;break; case 0x5802480C:v|=(1<<16)|(1<<26);break;
 case 0x52005008:v=0x0E|(16<<8);break; case 0x52005020:v=0;break;
 case 0x52004158:v=0;break;
 case 0x40013014:v=(1<<1)|(1<<3)|(1<<12)|(1<<0)|v;break;
 case 0x40000024:{double t=now*200e6;if(t<=tick2)t=tick2+40;tick2=t;v=(u32)(u64)t;break;}
 case 0x48021804:v=1;break; case 0x48021808:v=(u32)rand()*2654435761u;break;
 case 0x40022000:v|=1|(1<<12);break;
 case 0x40022040:v=(u32)(65535*pots[mux()]);break;
 case 0x40020000:case 0x40020004:case 0x40020400:case 0x40020404:{int s=(w>=0x40020400?8:0)+((w&4)?4:0);static const int sh[4]={0,6,16,22};v=0;for(int i=0;i<4;i++)v|=(flags[s+i]&0x3d)<<sh[i];break;}
 case 0x40005418: case 0x40005818: case 0x40005c18: case 0x58001c18: v|=1;break; // I2C: ready, empty
 }
 if(w>=0x58020000&&w<0x58022c00&&(w&0x3ff)==0x10){v=in[(w-0x58020000)>>10];}
 return sz==4?v:(v>>((a&3)*8))&((1ull<<(sz*8))-1);}
static void wcb(uc_engine*,u64 o,unsigned sz,u64 val,void*u){u32 a=A0+(u32)(uintptr_t)u+(u32)o,w=a&~3u;if(trace)seen[w|1]++;
 u32 v=(u32)val; if(w==0x40013020){for(unsigned i=0;i<sz;i++)oled(v>>(8*i));return;}
 if(sz<4){u32 m=((1u<<(sz*8))-1)<<((a&3)*8);v=(X(w)&~m)|((v<<((a&3)*8))&m);}
 if(w>=0x58020000&&w<0x58022c00&&(w&0x3ff)==0x18){u32&od=X((w&~0x3ffu)+0x14);od=(od|(v&0xffff))&~(v>>16);return;}
 if(w==0x40022000){X(w)&=~v;return;}
 if(w==0x40022008){v&=~(1u<<31);if((v&4)&&(v&1)){adcRun=true;adcAt=now+20e-6;}if(v&(1<<4)){v&=~(4u|(1u<<4));adcRun=false;}if(v&2){v&=~3u;}X(w)=v;return;}
 if((w&~0xCu)==0x40020000||(w&~0xCu)==0x40020400){ if(w&8){int s=(w>=0x40020400?8:0)+((w&4)?4:0);static const int sh[4]={0,6,16,22};for(int i=0;i<4;i++)flags[s+i]&=~((v>>sh[i])&0x3d);}return;}
 {static const u32 ib[]={0x40005400,0x40005800,0x40005C00,0x58001C00};static const int ev[]={31,33,72,95};
  for(int k=0;k<4;k++)if(w>=ib[k]&&w<ib[k]+0x2c){u32 b=ib[k];if(w==b+0x1C){X(b+0x18)&=~v;return;} if(w==b+0x18)return; if(w==b){X(w)=v;if(!(v&1))X(b+0x18)=0;}
    if(w==b+4){if(v&(1<<13)){v&=~(1u<<13);X(b+0x18)|=(1<<4)|(1<<5);if(trace)fprintf(stderr,"i2c%d to %02x at %.3f\n",k+1,(v&0x3ff)>>1,now);}X(w)=v;}
    if((X(b+0x18)>>4&1&&X(b)>>4&1)||(X(b+0x18)>>5&1&&X(b)>>5&1))pend[ev[k]]=1; if(w==b||w==b+4)return;}}
 u32 was=X(w);X(w)=v;
 for(int k=0;k<2;k++)if(w>=D[k]+0x10&&w<D[k]+0xD0){int s=k*8+(w-D[k]-0x10)/0x18;if((w-D[k]-0x10)%0x18==0&&(v&1)&&!(was&1))dmaStart(s);}
}
static u64 rs(uc_engine*,u64 o,unsigned sz,void*){u32 a=0xE0000000u+(u32)o,w=a&~3u,v=X(w);
 if(w==0xE000E010)v|=1<<16; if(w==0xE000ED00)v=0x411FC271; if(w==0xE000ED08)v=vtor; if(w==0xE0001004){v=(u32)(u64)(now*480e6+ran);}
 if(w==0xE000ED80)v=0; if(w==0xE000E018)v=(u32)((1-fmod(now*1000,1))*479999);
 return sz==4?v:(v>>((a&3)*8))&((1ull<<(sz*8))-1);}
static void ws(uc_engine*,u64 o,unsigned sz,u64 val,void*){u32 a=0xE0000000u+(u32)o,w=a&~3u,v=(u32)val;
 if(a>=0xE000E400&&a<0xE000E500){for(unsigned i=0;i<sz;i++)prio[a-0xE000E400+i]=v>>(8*i);return;}
 if(w>=0xE000E100&&w<0xE000E120){for(int i=0;i<32;i++)if(v>>i&1)en[(w-0xE000E100)*8+i]=1;return;}
 if(w>=0xE000E180&&w<0xE000E1A0){for(int i=0;i<32;i++)if(v>>i&1)en[(w-0xE000E180)*8+i]=0;return;}
 if(w>=0xE000E200&&w<0xE000E220){for(int i=0;i<32;i++)if(v>>i&1)pend[(w-0xE000E200)*8+i]=1;return;}
 if(w>=0xE000E280&&w<0xE000E2A0){for(int i=0;i<32;i++)if(v>>i&1)pend[(w-0xE000E280)*8+i]=0;return;}
 if(sz<4){u32 m=((1u<<(sz*8))-1)<<((a&3)*8);v=(X(w)&~m)|((v<<((a&3)*8))&m);}
 if(w==0xE000ED08)vtor=v; if(w==0xE000E010)sysOn=(v&3)==3; X(w)=v;
 if(w==0xE000ED0C&&(v&4)){fprintf(stderr,"RESET asked at %.4f\n",now);uc_emu_stop(uc);} }
static bool bad(uc_engine*,uc_mem_type t,u64 a,int sz,int64_t v,void*){fprintf(stderr,"bad mem %d at %08x size %d, pc %08x lr %08x\n",t,(u32)a,sz,reg(UC_ARM_REG_PC),reg(UC_ARM_REG_LR));return false;}
static void intr(uc_engine*,u32 no,void*){fprintf(stderr,"exception %u pc %08x\n",no,reg(UC_ARM_REG_PC));uc_emu_stop(uc);}
static u32 ring[4096];static unsigned rp=0;static void blk(uc_engine*,u64 a,u32 size,void*){if(ring[(rp-1)&4095]!=(u32)a)ring[rp++&4095]=(u32)a;ran+=size*10/24; if(ran>=stopAt){budgetStop=true;uc_emu_stop(uc);}}

static double gd(int r){double d;uc_reg_read(uc,UC_ARM_REG_D0+r,&d);return d;} static void sd(int r,double d){uc_reg_write(uc,UC_ARM_REG_D0+r,&d);}
static float gs(int r){float d;uc_reg_read(uc,UC_ARM_REG_S0+r,&d);return d;} static void ss(int r,u32 d){uc_reg_write(uc,UC_ARM_REG_S0+r,&d);}
static u32 fb(float f){u32 u;memcpy(&u,&f,4);return u;}
static u64 dps=0;
static bool inv(uc_engine*,void*){u32 pc=reg(UC_ARM_REG_PC)&~1u;uint16_t h[2];uc_mem_read(uc,pc,h,4);u32 w=(u32)h[0]<<16|h[1];
 if((w&0xFFBF0FD0)==0xEEB70AC0){int d=(w>>12&15);sd(d,(double)gs((w&15)<<1|(w>>5&1)));dps++;u32 np=(pc+4)|1;uc_reg_write(uc,UC_ARM_REG_PC,&np);return true;}
 if((w&0xEF000F10)!=0xEE000B00&&(w&0xFF000F10)!=0xFE000B00){fprintf(stderr,"unknown %08x at %08x\n",w,pc);return false;}
 dps++;int d=(w>>12&15),n=(w>>16&15),m=w&15;bool D=w>>22&1,N=w>>7&1,M=w>>5&1;int sD=d<<1|D,sM=m<<1|M;u32 op=(w>>20&0xB),b6=w>>6&1;double a=gd(n),b=gd(m),r=0;bool wr=true;
 if((w>>28)==0xF){ if(!(w>>23&1)){u32 f=reg(UC_ARM_REG_CPSR)>>28;bool Z=f>>2&1,Nf=f>>3&1,V=f&1;int cc=w>>20&3;bool t=cc==0?Z:cc==1?V:cc==2?Nf==V:(!Z&&Nf==V);r=t?a:b;}
   else if((w>>20&0xB)==8){r=b6?fmin(a,b):fmax(a,b);}
   else {int k=w>>16&15;if(k>=8&&k<=11){r=k==8?round(b):k==9?nearbyint(b):k==10?ceil(b):floor(b);}else{double z=(k&3)==0?round(b):(k&3)==1?nearbyint(b):(k&3)==2?ceil(b):floor(b);ss(sD,N?(u32)(int32_t)max(-2147483648.,min(2147483647.,z)):(u32)max(0.,min(4294967295.,z)));wr=false;}} }
 else switch(op){
 case 0:r=b6?gd(d)-a*b:gd(d)+a*b;break; case 1:r=b6?-gd(d)-a*b:-gd(d)+a*b;break; case 2:r=b6?-(a*b):a*b;break; case 3:r=b6?a-b:a+b;break;
 case 8:r=a/b;break; case 9:r=b6?fma(-a,b,-gd(d))*1:fma(a,b,-gd(d));if(b6)r=-gd(d)-a*b;break; case 10:r=fma(b6?-a:a,b,gd(d));break;
 case 11:{ if(!b6){u32 i=(w>>12&0xF0)|(w&15);u64 e=((u64)(i>>7)<<63)|((u64)((i>>6&1)?0x3FC:0x400)<<52&0x7ff0000000000000ull);u64 bits=((u64)(i>>7&1)<<63);u32 ex=((i>>6&1)?0x3FC:0x400)|(i>>4&3);bits|=(u64)ex<<52|(u64)(i&15)<<48;(void)e;memcpy(&r,&bits,8);break;}
   int k=n;switch(k){case 0:r=N?fabs(b):b;break;case 1:r=N?sqrt(b):-b;break;
    case 4:case 5:{double x=gd(d),y=k==5?0:b;u32 f=x!=x||y!=y?3:x==y?6:x<y?8:2;u32 v;uc_reg_read(uc,UC_ARM_REG_FPSCR,&v);v=(v&0x0fffffff)|f<<28;uc_reg_write(uc,UC_ARM_REG_FPSCR,&v);wr=false;break;}
    case 6:r=N?trunc(b):nearbyint(b);break; case 7:if(N){ss(sD,fb((float)b));wr=false;}else r=nearbyint(b);break;
    case 8:{u32 v=fb(gs(sM));r=N?(double)(int32_t)v:(double)v;break;}
    case 12:case 13:{double z=N?trunc(b):nearbyint(b);if(z!=z)z=0;ss(sD,k==13?(u32)(int32_t)max(-2147483648.,min(2147483647.,z)):(u32)max(0.,min(4294967295.,z)));wr=false;break;}
    default:fprintf(stderr,"dp op2 %d %08x at %08x\n",k,w,pc);return false;}break;}
 default:fprintf(stderr,"dp %u %08x\n",op,w);return false;}
 if(wr)sd(d,r);u32 np=(pc+4)|1;uc_reg_write(uc,UC_ARM_REG_PC,&np);return true;}
static bool cvt(){return false;}
static map<u32,u64> prof; static bool profOn=false;
static const u32 TRAP=0x1FFF0000;
static bool stuck=false;
// runs from pc for at most n instructions, or until the trap. true if trap reached
static bool go(u64 n){budgetStop=false;stopAt=ran+n;u32 pc=reg(UC_ARM_REG_PC);uc_err e=uc_emu_start(uc,pc|1,TRAP,0,0);u32 at=reg(UC_ARM_REG_PC);
 if(e){fprintf(stderr,"%s pc %08x lr %08x t %.4f\n",uc_strerror(e),at,reg(UC_ARM_REG_LR),now);stuck=true;return true;}
 if(!budgetStop&&(at&~1u)!=TRAP){fprintf(stderr,"stopped pc %08x t %.4f\n",at,now);stuck=true;return true;}
 return (at&~1u)==TRAP;}
static map<int,u64> isrCost,isrCount;
static void isr(int vec){uc_context*c;uc_context_alloc(uc,&c);uc_context_save(uc,c);u32 sp=reg(UC_ARM_REG_SP);sp=(sp-0x70)&~7u;u32 lr=TRAP|1,pc=rd(vtor+4*vec);
 uc_reg_write(uc,UC_ARM_REG_SP,&sp);uc_reg_write(uc,UC_ARM_REG_LR,&lr);uc_reg_write(uc,UC_ARM_REG_PC,&pc);
 u64 b=ran;depth++;if(!go(200000000)){fprintf(stderr,"isr %d never ended, pc %08x\n",vec-16,reg(UC_ARM_REG_PC));stuck=true;}depth--;isrCost[vec-16]+=ran-b;isrCount[vec-16]++;isrRan+=ran-b;
 uc_context_restore(uc,c);uc_context_free(c);}
static void service(){u32 pm=reg(UC_ARM_REG_PRIMASK);if(pm&1)return;
 if(pendST){pendST=false;isr(15);}
 for(;;){int best=-1;for(int i=0;i<150;i++)if(pend[i]&&en[i]&&(best<0||prio[i]<prio[best]))best=i;if(best<0||stuck)break;pend[best]=0;isr(16+best);}}
static void show(FILE*f){for(int y=0;y<64;y+=2){for(int x=0;x<128;x++){bool a=ram[y/8][x+2]>>(y%8)&1,b=ram[(y+1)/8][x+2]>>((y+1)%8)&1;fputs(a?(b?"█":"▀"):(b?"▄":" "),f);}fputc('\n',f);}}
static void pgm(const char*n){FILE*f=fopen(n,"wb");fprintf(f,"P5 128 64 255\n");for(int y=0;y<64;y++)for(int x=0;x<128;x++)fputc(ram[y/8][x+2]>>(y%8)&1?255:0,f);fclose(f);}
static void al(int){if(0)fprintf(stderr,"t %.5f ran %.2fM (isr %.2fM) depth %d pc %08x lr %08x\n",now,ran/1e6,isrRan/1e6,depth,reg(UC_ARM_REG_PC),reg(UC_ARM_REG_LR));static u64 was=~0ull;if(ran==was){fprintf(stderr,"SPINNING. last blocks:");for(int i=160;i>0;i--)fprintf(stderr," %x",ring[(rp-i)&4095]&0xfffff);fputs("\n",stderr);_exit(3);}was=ran;alarm(20);}
struct Ev{double t;string what;int i;float v;};
int main(int c,char**v){
 signal(SIGALRM,al);alarm(2);
 u64 perMs=c>3?strtoull(v[3],0,10):100000; double secs=atof(v[2]);trace=getenv("TRACE");
 uc_open(UC_ARCH_ARM,(uc_mode)(UC_MODE_THUMB|UC_MODE_MCLASS),&uc);uc_ctl_set_cpu_model(uc,UC_CPU_ARM_CORTEX_M7);
 struct{u32 a,s;}m[]={{0,0x10000},{0x08000000,0x20000},{0x20000000,0x20000},{0x24000000,0x80000},{0x30000000,0x48000},{0x38000000,0x10000},{0x1FF00000,0x20000},{0x90000000,0x800000},{0xC0000000,0x4000000},{0x1FFF0000,0x1000}};
 for(auto&q:m)if(!(q.a==0x1FF00000)&&uc_mem_map(uc,q.a,q.s,UC_PROT_ALL))printf("map %x\n",q.a);uc_mem_map(uc,0x1FF1E000,0x2000,UC_PROT_READ);
 {vector<u8> ff(0x800000,0xff);uc_mem_write(uc,0x90000000,ff.data(),ff.size());}
 FILE*f=fopen(v[1],"rb");vector<u8> b(0x20000,0xff);size_t got=fread(b.data(),1,b.size(),f);fclose(f);uc_mem_write(uc,0x08000000,b.data(),b.size());printf("%zu bytes\n",got);
 u8 self[]={0xfe,0xe7};uc_mem_write(uc,TRAP,self,2);
 for(u32 q:{0x40000000u,0x48000000u,0x50000000u,0x51000000u,0x52000000u,0x58000000u,0x5C000000u})uc_mmio_map(uc,q,0x30000,rcb,(void*)(uintptr_t)(q-A0),wcb,(void*)(uintptr_t)(q-A0));uc_mmio_map(uc,0xE0000000,0x100000,rs,0,ws,0);
 uc_hook h1,h2,h3,h4;uc_hook_add(uc,&h4,UC_HOOK_INSN_INVALID,(void*)inv,0,1,0);uc_hook_add(uc,&h1,UC_HOOK_MEM_INVALID,(void*)bad,0,1,0);uc_hook_add(uc,&h2,UC_HOOK_INTR,(void*)intr,0,1,0);uc_hook_add(uc,&h3,UC_HOOK_BLOCK,(void*)blk,0,1,0);
 for(auto&x:in)x=0xffff; in[3]&=~(1u<<11); for(int i=0;i<8;i++)pots[i]=.5;
 vector<Ev> ev;if(c>4){FILE*e=fopen(v[4],"r");double t;char w[32];int i;float x;while(fscanf(e,"%lf %31s %d %f",&t,w,&i,&x)==4)ev.push_back({t,w,i,x});fclose(e);}
 u32 sp=rd(0x08000000),pc=rd(0x08000004);uc_reg_write(uc,UC_ARM_REG_SP,&sp);uc_reg_write(uc,UC_ARM_REG_PC,&pc);
 {u32 cp=0xF00000;(void)cp;u32 fpexc=1u<<30;uc_reg_write(uc,UC_ARM_REG_FPEXC,&fpexc);}
 static int half[16];size_t ne=0;double nextTick=.001;const double step=1./48000*4;double audioAt=0;auto t0=chrono::steady_clock::now();double auth=0;u64 aBlocks=0;double tone=0;
 double nextMain=0;
 while(now<secs&&!stuck){
  while(ne<ev.size()&&ev[ne].t<=now){auto&e=ev[ne++];static const int bt[][2]={{0,2},{0,3},{0,0}};/* rec D28 PA2, clear D16 PA3, menu D25 PA0 */
   if(e.what=="btn"){if(e.v>0)in[bt[e.i][0]]&=~(1u<<bt[e.i][1]);else in[bt[e.i][0]]|=1u<<bt[e.i][1];}
   else if(e.what=="pin"){int p=e.i/100,n=e.i%100;if(e.v>0)in[p]|=1u<<n;else in[p]&=~(1u<<n);}
   else if(e.what=="mux")pots[e.i]=e.v; else if(e.what=="tone")tone=e.v; else if(e.what=="show"){printf("---- %.2f s, %llu screens, main %.2f isr %.2f M\n",now,(unsigned long long)frames,mainRan/1e6,isrRan/1e6);char n[64];snprintf(n,64,"s%02d.pgm",e.i);pgm(n);}}
  now+=.00025; if(now>=nextTick){nextTick+=.001;if(sysOn)pendST=true;}
  if(adcRun&&now>=adcAt){int st=-1;for(int s=0;s<16;s++)if(on(s)&&req(s)==9)st=s;if(st>=0){u32 n=n0[st]?n0[st]:1;for(u32 i=0;i<n;i++){uint16_t q=(uint16_t)(65535*pots[mux()]);uc_mem_write(uc,S(st,12)+2*i,&q,2);}if(!(S(st,0)&0x100)){X(D[st/8]+0x10+0x18*(st%8))&=~1u;X(D[st/8]+0x10+0x18*(st%8)+4)=0;}raise(st,4);raise(st,5);adcAt=now+.00025;X(0x40022000)|=(1<<3)|(1<<2);}}
  // audio
  int rx=-1,tx=-1;for(int s=0;s<16;s++)if(on(s)&&(req(s)==87||req(s)==88)){if((S(s,0)>>6&3)==1)tx=s;else rx=s;}
  if(tx>=0&&rx>=0){auth+=.00025;u32 n=n0[rx];double halfT=n/4/48000.;if(auth>=halfT){auth-=halfT;int h=half[rx];half[rx]^=1;u32 sz=1u<<(S(rx,0)>>13&3),cnt=n/2;
     // the half that has just been played, and just been filled
     for(u32 i=0;i<cnt;i+=2){u32 q[2]={0,0};uc_mem_read(uc,S(tx,12)+(h*cnt+i)*sz,q,sz*2);double s[2];for(int k=0;k<2;k++){int32_t z=((int32_t)(q[k]<<8))>>8;s[k]=z/8388608.;}outL.push_back(s[0]);outR.push_back(s[1]);
       double t=ip++/48000.,w=pow(max(0.,sin(t*9)),2)*.3*sin(t*2*M_PI*(150+100*floor(fmod(t,3))))*tone;int32_t z=(int32_t)(w*8388607);u32 q2[2]={(u32)z&0xffffff,(u32)z&0xffffff};uc_mem_write(uc,S(rx,12)+(h*cnt+i)*sz,q2,sz*2);}
     raise(rx,h?5:4);raise(tx,h?5:4);aBlocks++;if(aBlocks==1)printf("audio starts at %.3f s: %u items of %u bytes\n",now,n,sz);}}
  service();if(stuck)break;
  u64 b0=ran;if(go(perMs/4)){stuck=true;}mainRan+=ran-b0;
  if(trace&&now>secs-.5)prof[reg(UC_ARM_REG_PC)]++;
 }
{printf("sp %08x lr %08x r4 %08x r5 %08x stack:",reg(UC_ARM_REG_SP),reg(UC_ARM_REG_LR),reg(UC_ARM_REG_R4),reg(UC_ARM_REG_R5));for(int i=0;i<60;i++){u32 q=rd(reg(UC_ARM_REG_SP)+4*i);if(q>0x08000000&&q<0x08020000&&(q&1))printf(" %08x",q);}puts("");}
 double wall=chrono::duration<double>(chrono::steady_clock::now()-t0).count();
 printf("double steps %llu\n",(unsigned long long)dps);printf("ran %.2f s in %.1f s. main %.1f M, isr %.1f M (%.1f M a second). audio blocks %llu, screens %llu. pc %08x\n",now,wall,mainRan/1e6,isrRan/1e6,isrRan/1e6/now,(unsigned long long)aBlocks,(unsigned long long)frames,reg(UC_ARM_REG_PC));
 for(auto&q:isrCount)printf("  irq %d: %llu times, %.0f each\n",q.first,(unsigned long long)q.second,(double)isrCost[q.first]/q.second);
 if(trace){for(auto&q:seen)if(q.second>200)printf("%08x%s x%llu\n",q.first&~1u,q.first&1?" w":"",(unsigned long long)q.second);for(auto&q:prof)if(q.second>5)printf("pc %08x %llu\n",q.first,(unsigned long long)q.second);}
 pgm("last.pgm");FILE*o=fopen("out.f32","wb");for(size_t i=0;i<outL.size();i++){fwrite(&outL[i],4,1,o);fwrite(&outR[i],4,1,o);}fclose(o);
}
