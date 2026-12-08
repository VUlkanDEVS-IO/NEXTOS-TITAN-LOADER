#define _POSIX_C_SOURCE 200809L
#include <SDL2/SDL.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include "runtime_adapter.h"
#include "apk_metadata.h"
#define W 640
#define H 480
#define VISIBLE 4
typedef struct { char name[256],title[128],slug[128],type[8],icon_file[320]; unsigned long long bytes; int extracted; SDL_Texture *icon; } App;
typedef struct { Uint8 bg[3],panel[3],panel2[3],accent[3],fg[3],muted[3],good[3],warn[3],bad[3]; } Palette;
static const Palette palettes[3]={
 {{10,13,22},{19,25,39},{30,40,59},{255,126,44},{242,246,253},{137,155,180},{88,215,145},{255,190,82},{255,103,112}},
 {{8,18,28},{14,32,47},{20,45,64},{52,190,220},{237,248,252},{130,166,184},{88,215,160},{255,196,92},{255,110,120}},
 {{10,17,18},{17,29,29},{23,43,40},{109,210,135},{239,250,241},{139,174,149},{116,225,151},{255,198,92},{255,105,111}}
};
enum { LIBRARY,DETAILS,DELETE_SCREEN,SETTINGS };
enum { DELETE_ORIGINAL,DELETE_EXTRACTED,DELETE_BOTH };
static App *apps;
static size_t app_count,app_capacity;
static int selected,offset,screen,delete_choice,theme_id,running=1;
static char notice[128]="COPIE APK / XAPK / APKM PARA A PASTA APK";
static SDL_GameController *controller;
static SDL_Joystick *joystick;
static SDL_Renderer *global_renderer;
static int raw_a=0,raw_b=1,raw_x=2,raw_y=3,raw_select=8,raw_start=9;
static const uint8_t font[36][7]={
{14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},{30,17,17,17,17,17,30},
{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},{14,17,16,23,17,17,15},{17,17,17,31,17,17,17},
{14,4,4,4,4,4,14},{7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
{17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},{30,17,17,30,16,16,16},
{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},
{17,17,17,17,17,17,14},{17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
{17,17,10,4,4,4,4},{31,1,2,4,8,16,31},{14,17,19,21,25,17,14},{4,12,4,4,4,4,14},
{14,17,1,2,4,8,31},{30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
{14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,1,14}
};
static const Palette *P(void){return &palettes[theme_id%3];}
static void box(SDL_Renderer*r,int x,int y,int w,int h,const Uint8*c){SDL_Rect q={x,y,w,h};SDL_SetRenderDrawColor(r,c[0],c[1],c[2],255);SDL_RenderFillRect(r,&q);}
static void outline(SDL_Renderer*r,int x,int y,int w,int h,const Uint8*c){SDL_Rect q={x,y,w,h};SDL_SetRenderDrawColor(r,c[0],c[1],c[2],255);SDL_RenderDrawRect(r,&q);}
static void txt(SDL_Renderer*r,int x,int y,const char*s,int scale,const Uint8*c,int limit){
 SDL_SetRenderDrawColor(r,c[0],c[1],c[2],255);int n=0;
 while(*s&&(limit<0||n<limit)){unsigned char ch=(unsigned char)toupper((unsigned char)*s++);const uint8_t*rows=NULL;
  if(ch>='A'&&ch<='Z')rows=font[ch-'A'];else if(ch>='0'&&ch<='9')rows=font[26+ch-'0'];
  for(int yy=0;yy<7;yy++){uint8_t b=rows?rows[yy]:0;if(!rows){if(ch=='-')b=yy==3?14:0;else if(ch=='_')b=yy==6?31:0;else if(ch=='.')b=yy==6?4:0;else if(ch==':')b=(yy==2||yy==5)?4:0;else if(ch=='?')b=(uint8_t[]){14,17,1,2,4,0,4}[yy];}
   for(int xx=0;xx<5;xx++)if(b&(1u<<(4-xx))){SDL_Rect p={x+xx*scale,y+yy*scale,scale,scale};SDL_RenderFillRect(r,&p);}
  }x+=6*scale;n++;
 }
}
static void fit(SDL_Renderer*r,int x,int y,const char*s,int scale,const Uint8*c,int width){txt(r,x,y,s,scale,c,width/(6*scale));}
static int suffix(const char*s,const char*ext){size_t a=strlen(s),b=strlen(ext);return a>=b&&strcasecmp(s+a-b,ext)==0;}
static int supported(const char*s){return suffix(s,".apk")||suffix(s,".xapk")||suffix(s,".apkm")||suffix(s,".apks");}
static int safe_name(const char*s){return s&&*s&&strlen(s)<255&&s[0]!='.'&&!strchr(s,'/')&&!strchr(s,'\\');}
static void slugify(const char*name,char out[128]){size_t j=0;int dash=0;for(size_t i=0;name[i]&&j<126;i++){unsigned char c=(unsigned char)name[i];if(isalnum(c)){out[j++]=(char)tolower(c);dash=0;}else if(!dash&&j){out[j++]='-';dash=1;}}while(j&&out[j-1]=='-')j--;if(!j){strcpy(out,"android-app");return;}out[j]='\0';}
static int marked(const char*slug){char p[320];struct stat st;if(snprintf(p,sizeof(p),"./extracted/%s/.darkloader-extracted",slug)>=(int)sizeof(p))return 0;return stat(p,&st)==0&&S_ISREG(st.st_mode);}
static int cmp_app(const void*a,const void*b){return strcasecmp(((const App*)a)->name,((const App*)b)->name);}
static void fallback_title(const char *filename,char output[128]){
 size_t length=strlen(filename),limit=length,out=0;
 for(size_t i=length;i>0;i--){if(filename[i-1]=='.'){limit=i-1;break;}}
 for(size_t i=0;i<limit&&out<126;i++){char c=filename[i];output[out++]=(c=='_'||c=='-')?' ':c;}
 while(out>0&&output[out-1]==' ')out--;output[out]='\0';
 if(out==0)strcpy(output,"ANDROID APP");
}
static void load_app_metadata(App *app){
 char apk_path[384],cache_dir[256],icon_path[384],label[128];struct stat st;
 app->icon=NULL;app->icon_file[0]='\0';fallback_title(app->name,app->title);apk_path[0]='\0';
 if(app->extracted){
  int n=snprintf(apk_path,sizeof(apk_path),"./extracted/%s/base.apk",app->slug);
  if(n<0||(size_t)n>=sizeof(apk_path)||stat(apk_path,&st)!=0||!S_ISREG(st.st_mode))apk_path[0]='\0';
 }
 if(apk_path[0]=='\0'&&strcmp(app->type,"APK")==0){
  int n=snprintf(apk_path,sizeof(apk_path),"./apk/%s",app->name);
  if(n<0||(size_t)n>=sizeof(apk_path)||stat(apk_path,&st)!=0||!S_ISREG(st.st_mode)||st.st_size<8)apk_path[0]='\0';
 }
 if(apk_path[0]=='\0')return;
 if(snprintf(cache_dir,sizeof(cache_dir),"./cache/%s",app->slug)>=(int)sizeof(cache_dir))return;
 if((mkdir("./cache",0755)!=0&&errno!=EEXIST)||(mkdir(cache_dir,0755)!=0&&errno!=EEXIST))return;
 if(snprintf(icon_path,sizeof(icon_path),"%s/icon.png",cache_dir)>=(int)sizeof(icon_path))return;
 unlink(icon_path);label[0]='\0';
 (void)apk_metadata_extract(apk_path,label,sizeof(label),icon_path);
 if(label[0]!='\0')snprintf(app->title,sizeof(app->title),"%s",label);
 if(global_renderer&&stat(icon_path,&st)==0&&S_ISREG(st.st_mode)&&st.st_size>8){
  SDL_Surface *surface=apk_png_load(icon_path);
  if(surface){app->icon=SDL_CreateTextureFromSurface(global_renderer,surface);SDL_FreeSurface(surface);}
 }
 if(app->icon)snprintf(app->icon_file,sizeof(app->icon_file),"%s",icon_path);
}
static void load_controls(void){
 FILE *f=fopen("./controls.cfg","r");char line[96],key[32];int value;
 if(!f)return;
 while(fgets(line,sizeof(line),f)){
  if(sscanf(line,"%31[^=]=%d",key,&value)!=2||value<0||value>63)continue;
  if(!strcmp(key,"A"))raw_a=value;else if(!strcmp(key,"B"))raw_b=value;
  else if(!strcmp(key,"X"))raw_x=value;else if(!strcmp(key,"Y"))raw_y=value;
  else if(!strcmp(key,"SELECT"))raw_select=value;else if(!strcmp(key,"START"))raw_start=value;
 }
 fclose(f);
}
static void destroy_app_icons(void){
 if(!global_renderer)return;
 for(size_t i=0;i<app_count;i++){if(apps[i].icon){SDL_DestroyTexture(apps[i].icon);apps[i].icon=NULL;}}
}
static App*current(void){return selected>=0&&(size_t)selected<app_count?&apps[selected]:NULL;}
static void refresh(void){
 destroy_app_icons();
 DIR*d=opendir("./apk");struct dirent*e;app_count=0;
 if(!d){mkdir("./apk",0755);d=opendir("./apk");}
 if(!d){strcpy(notice,"NAO FOI POSSIVEL ABRIR APK/");return;}
 while((e=readdir(d))!=NULL){struct stat st;char p[320];if(!safe_name(e->d_name)||!supported(e->d_name))continue;
  if(snprintf(p,sizeof(p),"./apk/%s",e->d_name)>=(int)sizeof(p)||lstat(p,&st)!=0||!S_ISREG(st.st_mode))continue;
  if(app_count==app_capacity){size_t n=app_capacity?app_capacity*2:16;App*q=(App*)realloc(apps,n*sizeof(*apps));if(!q){strcpy(notice,"MEMORIA INSUFICIENTE");break;}apps=q;app_capacity=n;}
  App*a=&apps[app_count++];memset(a,0,sizeof(*a));snprintf(a->name,sizeof(a->name),"%s",e->d_name);slugify(e->d_name,a->slug);
  a->bytes=(unsigned long long)st.st_size;strcpy(a->type,suffix(e->d_name,".xapk")?"XAPK":suffix(e->d_name,".apkm")?"APKM":suffix(e->d_name,".apks")?"APKS":"APK");a->extracted=marked(a->slug);load_app_metadata(a);
 }
 closedir(d);qsort(apps,app_count,sizeof(*apps),cmp_app);if(!app_count)selected=offset=0;else if((size_t)selected>=app_count)selected=(int)app_count-1;
 if(selected<offset) offset=selected;
 if(selected>=offset+VISIBLE) offset=selected-VISIBLE+1;
 if(offset<0) offset=0;
}
static void load_theme(void){FILE*f=fopen("./theme.cfg","r");int v=0;if(f){if(fscanf(f,"%d",&v)==1&&(v>=0&&v<3))theme_id=v;fclose(f);}}
static void save_theme(void){FILE*f=fopen("./theme.cfg","w");if(f){fprintf(f,"%d\n",theme_id);fclose(f);}}
static int manage(const char*action,const char*name){
 pid_t pid=fork();int st=0;if(pid<0){strcpy(notice,"FALHA AO INICIAR GERENCIADOR");return -1;}
 if(pid==0){int fd=open("./logs/last-action.log",O_WRONLY|O_CREAT|O_TRUNC,0644);if(fd>=0){dup2(fd,1);dup2(fd,2);close(fd);}execl("./manage-apk.sh","./manage-apk.sh",action,name,(char*)NULL);_exit(127);}
 while(waitpid(pid,&st,0)<0){if(errno==EINTR)continue;break;}refresh();
 if(WIFEXITED(st)&&WEXITSTATUS(st)==0)strcpy(notice,"OPERACAO CONCLUIDA");else strcpy(notice,"FALHA - CONSULTE LOGS");return WIFEXITED(st)?WEXITSTATUS(st):-1;
}
static void extract_app(void){App*a=current();if(a)manage("extract",a->name);}
static void delete_app(void){App*a=current();if(!a)return;manage(delete_choice==DELETE_ORIGINAL?"delete-apk":delete_choice==DELETE_EXTRACTED?"delete-extracted":"delete-both",a->name);screen=LIBRARY;}
static void launch_app(void){App*a=current();char p[320],reason[160];if(!a)return;if(!a->extracted){strcpy(notice,"EXTRAIA O APP PRIMEIRO");return;}snprintf(p,sizeof(p),"./extracted/%s",a->slug);if(nextos_runtime_launch(p,reason,sizeof(reason))) snprintf(notice,sizeof(notice),"%.127s",reason); else strcpy(notice,"APLICATIVO ENCERRADO");}
static void draw_line(SDL_Renderer*r,int x1,int y1,int x2,int y2,const Uint8*c){
 SDL_SetRenderDrawColor(r,c[0],c[1],c[2],255);
 SDL_RenderDrawLine(r,x1,y1,x2,y2);
}
static void draw_circle(SDL_Renderer*r,int cx,int cy,int radius,const Uint8*c){
 SDL_SetRenderDrawColor(r,c[0],c[1],c[2],255);
 for(int y=-radius;y<=radius;y++){
  int remain=radius*radius-y*y;
  int x=0;
  while((x+1)*(x+1)<=remain)x++;
  SDL_RenderDrawLine(r,cx-x,cy+y,cx+x,cy+y);
 }
}
static void draw_chip(SDL_Renderer*r,int x,int y,const char*label,const Uint8*bg,const Uint8*fg){
 int w=(int)strlen(label)*6+12;
 box(r,x,y,w,17,bg);
 txt(r,x+6,y+5,label,1,fg,-1);
}
static void draw_app_title(SDL_Renderer*r,int x,int y,const char*title,int scale,const Uint8*c,int width){
 fit(r,x,y,title,scale,c,width);
}
static void draw_app_icon(SDL_Renderer*r,const App*a,int x,int y,int size){
 const Palette*p=P();if(a->icon){SDL_Rect dst={x,y,size,size};SDL_RenderCopy(r,a->icon,NULL,&dst);outline(r,x,y,size,size,p->muted);return;}
 unsigned int hash=2166136261u;
 for(size_t i=0;a->slug[i];i++){hash^=(unsigned char)a->slug[i];hash*=16777619u;}
 Uint8 icon[3]={(Uint8)(65+(hash&127u)),(Uint8)(55+((hash>>8)&127u)),(Uint8)(70+((hash>>16)&127u))};
 box(r,x,y,size,size,p->panel2);outline(r,x,y,size,size,p->muted);
 draw_circle(r,x+size/2,y+size/2,size/2-7,icon);
 draw_circle(r,x+size/2,y+size/2,size/2-12,p->panel);
 char initials[3]={'A','P','\0'};
 if(a->name[0])initials[0]=(char)toupper((unsigned char)a->name[0]);
 for(size_t i=1;a->name[i];i++){if(isalnum((unsigned char)a->name[i])){initials[1]=(char)toupper((unsigned char)a->name[i]);break;}}
 int scale=size>=70?3:2;
 txt(r,x+(size-12*scale)/2,y+(size-7*scale)/2,initials,scale,p->fg,2);
}

static void header(SDL_Renderer*r,const char*sub){
 const Palette*p=P();box(r,0,0,W,H,p->bg);
 for(int x=0;x<W;x+=32)draw_line(r,x,72,x,405,p->panel);
 for(int y=80;y<405;y+=32)draw_line(r,0,y,W,y,p->panel);
 box(r,0,0,W,62,p->panel);
 box(r,18,11,34,34,p->accent);outline(r,18,11,34,34,p->accent);
 draw_circle(r,35,28,9,p->fg);draw_circle(r,35,30,4,p->panel);
 draw_line(r,35,18,35,9,p->accent);draw_line(r,28,22,23,16,p->accent);draw_line(r,42,22,47,16,p->accent);
 txt(r,63,13,"DARK",3,p->fg,-1);txt(r,143,13,"LOADER",3,p->accent,-1);
 txt(r,64,40,"APP CENTER / TITAN ENGINE",1,p->muted,-1);
 txt(r,520,18,"R36S",2,p->fg,-1);txt(r,520,42,"640 X 480",1,p->muted,-1);
 draw_line(r,18,69,622,69,p->panel2);
 txt(r,20,82,sub,2,p->fg,-1);
}
static void footer(SDL_Renderer*r,const char*keys){
 const Palette*p=P();box(r,0,414,W,66,p->panel);
 draw_line(r,18,414,622,414,p->panel2);
 fit(r,20,426,keys,1,p->fg,600);
 fit(r,20,448,notice,1,p->muted,600);
}

static void library(SDL_Renderer*r){
 const Palette*p=P();char total[32];
 header(r,"MINHA BIBLIOTECA");
 snprintf(total,sizeof(total),"%lu APPS",(unsigned long)app_count);
 draw_chip(r,346,82,total,p->panel2,p->fg);
 draw_chip(r,445,82,"Y ATUALIZAR",p->accent,p->bg);
 if(!app_count){
  box(r,18,111,426,275,p->panel);outline(r,18,111,426,275,p->panel2);
  draw_circle(r,230,190,43,p->panel2);
  App sample={0};strcpy(sample.name,"APK");strcpy(sample.slug,"empty");
  draw_app_icon(r,&sample,202,162,56);
  txt(r,104,252,"SUA BIBLIOTECA ESTA VAZIA",1,p->fg,-1);
  txt(r,105,276,"COLOQUE APKs NA PASTA",1,p->muted,-1);
  txt(r,157,299,"DARKLOADER/APK",1,p->accent,-1);
  txt(r,105,337,"APK / XAPK / APKM / APKS",1,p->muted,-1);
 }else{
  int first=(selected/VISIBLE)*VISIBLE;
  for(int slot=0;slot<VISIBLE;slot++){
   size_t index=(size_t)(first+slot);if(index>=app_count)break;
   int col=slot%2,row=slot/2,x=18+col*215,y=111+row*140;
   App*a=&apps[index];
   box(r,x,y,207,130,(int)index==selected?p->panel2:p->panel);
   outline(r,x,y,207,130,(int)index==selected?p->accent:p->panel2);
   if((int)index==selected)box(r,x+1,y+1,3,128,p->accent);
   draw_app_icon(r,a,x+12,y+19,58);
   draw_app_title(r,x+82,y+20,a->title,1,p->fg,114);
   draw_chip(r,x+82,y+43,a->type,p->panel2,p->muted);
   if(a->extracted)draw_chip(r,x+82,y+68,"EXTRAIDO",p->good,p->bg);
   else draw_chip(r,x+82,y+68,"PENDENTE",p->warn,p->bg);
   char size[24];snprintf(size,sizeof(size),"%.1f MB",(double)a->bytes/1048576.0);
   txt(r,x+82,y+102,size,1,p->muted,-1);
   if((int)index==selected)draw_circle(r,x+194,y+13,4,p->accent);
  }
  if(app_count>VISIBLE){
   char page[24];unsigned int page_now=(unsigned int)(selected/VISIBLE+1);unsigned int page_max=(unsigned int)((app_count+VISIBLE-1)/VISIBLE);if(page_now>9999U)page_now=9999U;if(page_max>9999U)page_max=9999U;snprintf(page,sizeof(page),"PAG %u / %u",page_now,page_max);
   txt(r,350,390,page,1,p->muted,-1);
  }
 }
 box(r,455,111,167,275,p->panel);outline(r,455,111,167,275,p->panel2);
 txt(r,469,126,"PAINEL RAPIDO",1,p->accent,-1);
 App*a=current();
 if(a){
  draw_app_icon(r,a,508,151,62);
  draw_app_title(r,467,224,a->title,1,p->fg,142);
  txt(r,467,246,a->type,1,p->muted,-1);
  if(a->extracted)draw_chip(r,467,266,"EXTRAIDO",p->good,p->bg);
  else draw_chip(r,467,266,"NAO EXTRAIDO",p->warn,p->bg);
  draw_line(r,467,294,609,294,p->panel2);
  txt(r,467,307,"A DETALHES",1,p->fg,-1);
  txt(r,467,326,"Y EXTRAIR",1,p->fg,-1);
  txt(r,467,345,"X APAGAR",1,p->bad,-1);
 }else{
  txt(r,471,177,"SEM APPS",2,p->fg,-1);
  txt(r,471,218,"ADICIONE SEUS",1,p->muted,-1);
  txt(r,471,237,"ARQUIVOS APK",1,p->muted,-1);
 }
 footer(r,"A DETALHES   Y EXTRAIR   X APAGAR   START/SELECT TEMAS");
}

static void details(SDL_Renderer*r){
 const Palette*p=P();App*a=current();char size[48];
 if(!a){screen=LIBRARY;return;}
 header(r,"DETALHES DO APLICATIVO");
 box(r,18,111,604,275,p->panel);outline(r,18,111,604,275,p->panel2);
 draw_app_icon(r,a,43,137,92);
 draw_app_title(r,156,145,a->title,2,p->fg,435);
 txt(r,156,177,a->type,1,p->muted,-1);
 if(a->extracted)draw_chip(r,156,198,"EXTRAIDO NO CARTAO",p->good,p->bg);
 else draw_chip(r,156,198,"AINDA NAO EXTRAIDO",p->warn,p->bg);
 snprintf(size,sizeof(size),"TAMANHO %.1f MB",(double)a->bytes/1048576.0);
 txt(r,43,252,size,1,p->muted,-1);
 txt(r,43,278,"ARQUIVO ORIGINAL",1,p->muted,-1);
 fit(r,43,297,a->name,1,p->fg,540);
 draw_line(r,43,322,596,322,p->panel2);
 txt(r,43,341,nextos_runtime_is_ready()?"TITAN ENGINE DISPONIVEL":"TITAN ENGINE AINDA NAO INTEGRADO",1,
     nextos_runtime_is_ready()?p->good:p->warn,-1);
 footer(r,"A ABRIR   Y EXTRAIR   X APAGAR   B VOLTAR");
}

static void delete_screen(SDL_Renderer*r){
 const Palette*p=P();App*a=current();
 const char*opts[]={"APK ORIGINAL","ARQUIVOS EXTRAIDOS","APK E EXTRAIDOS"};
 if(!a){screen=LIBRARY;return;}
 header(r,"CONFIRMAR EXCLUSAO");
 box(r,40,111,560,275,p->panel);outline(r,40,111,560,275,p->bad);
 txt(r,64,139,"APAGAR ARQUIVOS DE:",1,p->muted,-1);
 draw_app_title(r,64,165,a->title,2,p->fg,500);
 for(int i=0;i<3;i++){
  int y=221+i*43;
  if(i==delete_choice){box(r,60,y-8,520,34,p->panel2);outline(r,60,y-8,520,34,p->bad);draw_circle(r,78,y+8,4,p->bad);}
  txt(r,96,y,opts[i],1,i==delete_choice?p->fg:p->muted,-1);
 }
 footer(r,"A CONFIRMAR EXCLUSAO   B CANCELAR");
}

static void settings(SDL_Renderer*r){
 const Palette*p=P();char total[32];
 const char*names[]={"MAGMA","OCEANO","FLORESTA"};
 header(r,"PERSONALIZAR DARK LOADER");
 box(r,18,111,604,275,p->panel);outline(r,18,111,604,275,p->panel2);
 txt(r,42,136,"TEMA VISUAL",1,p->muted,-1);
 box(r,42,162,256,78,p->panel2);outline(r,42,162,256,78,p->accent);
 draw_circle(r,76,201,19,p->accent);txt(r,109,192,names[theme_id],2,p->fg,-1);
 txt(r,42,265,"A TROCAR TEMA",1,p->fg,-1);
 txt(r,42,299,"Y ATUALIZAR BIBLIOTECA",1,p->fg,-1);
 snprintf(total,sizeof(total),"%lu APLICATIVOS",(unsigned long)app_count);
 txt(r,42,346,total,1,p->muted,-1);
 txt(r,350,136,"TITAN ENGINE",1,p->muted,-1);
 fit(r,350,166,nextos_runtime_status(),1,nextos_runtime_is_ready()?p->good:p->warn,245);
 txt(r,350,210,"PASTA DOS APKs",1,p->muted,-1);
 txt(r,350,232,"ROMs/PORTS/DARKLOADER/APK",1,p->fg,44);
 txt(r,350,277,"PASTA EXTRAIDA",1,p->muted,-1);
 txt(r,350,299,"DARKLOADER/EXTRACTED",1,p->fg,44);
 footer(r,"A / ESQUERDA / DIREITA TROCA TEMA   Y ATUALIZAR   B VOLTAR");
}

static void up(void){
 if(screen==DELETE_SCREEN){if(delete_choice>0)delete_choice--;return;}
 if(screen==SETTINGS){theme_id=(theme_id+2)%3;save_theme();return;}
 if(screen!=LIBRARY||selected<2)return;
 selected-=2;
}

static void down(void){
 if(screen==DELETE_SCREEN){if(delete_choice<DELETE_BOTH)delete_choice++;return;}
 if(screen==SETTINGS){theme_id=(theme_id+1)%3;save_theme();return;}
 if(screen!=LIBRARY||(size_t)(selected+2)>=app_count)return;
 selected+=2;
}

static void left(void){
 if(screen==DELETE_SCREEN){if(delete_choice>0)delete_choice--;}
 else if(screen==SETTINGS){theme_id=(theme_id+2)%3;save_theme();}
 else if(screen==LIBRARY&&selected>0)selected--;
}
static void right(void){
 if(screen==DELETE_SCREEN){if(delete_choice<DELETE_BOTH)delete_choice++;}
 else if(screen==SETTINGS){theme_id=(theme_id+1)%3;save_theme();}
 else if(screen==LIBRARY&&(size_t)(selected+1)<app_count)selected++;
}
static void activate(void){
 if(screen==LIBRARY){if(current())screen=DETAILS;}
 else if(screen==DETAILS)launch_app();
 else if(screen==DELETE_SCREEN)delete_app();
 else{theme_id=(theme_id+1)%3;save_theme();strcpy(notice,"TEMA ATUALIZADO");}
}

static void extract_action(void){if(screen==LIBRARY||screen==DETAILS)extract_app();else if(screen==SETTINGS){refresh();strcpy(notice,"BIBLIOTECA ATUALIZADA");}}
static void delete_action(void){if((screen==LIBRARY||screen==DETAILS)&&current()){delete_choice=DELETE_ORIGINAL;screen=DELETE_SCREEN;}}
static void back_action(void){if(screen==LIBRARY){strcpy(notice,"START OU SELECT ABRE OS TEMAS");return;}else if(screen==DELETE_SCREEN)screen=DETAILS;else screen=LIBRARY;}
static void open_settings(void){screen=screen==SETTINGS?LIBRARY:SETTINGS;}
static void render(SDL_Renderer*r){if(screen==LIBRARY)library(r);else if(screen==DETAILS)details(r);else if(screen==DELETE_SCREEN)delete_screen(r);else settings(r);}
int main(void){
 int capture=getenv("DARKLOADER_CAPTURE")!=NULL;
 if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMECONTROLLER|SDL_INIT_EVENTS)!=0){fprintf(stderr,"SDL_Init: %s\n",SDL_GetError());return 1;}
 SDL_Window*w=SDL_CreateWindow("DARK LOADER",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,W,H,capture?SDL_WINDOW_HIDDEN:SDL_WINDOW_FULLSCREEN_DESKTOP);
 if(!w){fprintf(stderr,"SDL_CreateWindow: %s\n",SDL_GetError());SDL_Quit();return 1;}
 SDL_Renderer*r=SDL_CreateRenderer(w,-1,capture?SDL_RENDERER_SOFTWARE:(SDL_RENDERER_ACCELERATED|SDL_RENDERER_PRESENTVSYNC));
 if(!r)r=SDL_CreateRenderer(w,-1,SDL_RENDERER_SOFTWARE);
 if(!r){SDL_DestroyWindow(w);SDL_Quit();return 1;}
 SDL_RenderSetLogicalSize(r,W,H);mkdir("./apk",0755);mkdir("./extracted",0755);mkdir("./runtime",0755);mkdir("./logs",0755);mkdir("./cache",0755);load_theme();global_renderer=r;load_controls();refresh();
 if(SDL_NumJoysticks()>0){if(SDL_IsGameController(0))controller=SDL_GameControllerOpen(0);if(controller==NULL)joystick=SDL_JoystickOpen(0);}
 if(capture){
  mkdir("./screenshots",0755);
  if(app_count==0){
   FILE*sample=fopen("./apk/Clash Royale.apk","ab");if(sample)fclose(sample);
   sample=fopen("./apk/Brawl Stars.xapk","ab");if(sample)fclose(sample);
   sample=fopen("./apk/Minecraft.apk","ab");if(sample)fclose(sample);
   refresh();
  }
  SDL_Surface*s=SDL_CreateRGBSurfaceWithFormat(0,W,H,32,SDL_PIXELFORMAT_ARGB8888);
  if(!s)return 2;
  render(r);SDL_RenderPresent(r);
  int ok=SDL_RenderReadPixels(r,NULL,SDL_PIXELFORMAT_ARGB8888,s->pixels,s->pitch)==0&&SDL_SaveBMP(s,"./screenshots/01-library.bmp")==0;
  screen=DETAILS;render(r);SDL_RenderPresent(r);
  ok=ok&&SDL_RenderReadPixels(r,NULL,SDL_PIXELFORMAT_ARGB8888,s->pixels,s->pitch)==0&&SDL_SaveBMP(s,"./screenshots/02-details.bmp")==0;
  screen=DELETE_SCREEN;render(r);SDL_RenderPresent(r);
  ok=ok&&SDL_RenderReadPixels(r,NULL,SDL_PIXELFORMAT_ARGB8888,s->pixels,s->pitch)==0&&SDL_SaveBMP(s,"./screenshots/03-delete-confirm.bmp")==0;
  screen=SETTINGS;render(r);SDL_RenderPresent(r);
  ok=ok&&SDL_RenderReadPixels(r,NULL,SDL_PIXELFORMAT_ARGB8888,s->pixels,s->pitch)==0&&SDL_SaveBMP(s,"./screenshots/04-settings.bmp")==0;
  SDL_FreeSurface(s);if(controller)SDL_GameControllerClose(controller);
  free(apps);SDL_DestroyRenderer(r);SDL_DestroyWindow(w);SDL_Quit();return ok?0:1;
 }
 while(running){SDL_Event e;while(SDL_PollEvent(&e)){if(e.type==SDL_QUIT)running=0;
  if(e.type==SDL_KEYDOWN)switch(e.key.keysym.sym){case SDLK_UP:up();break;case SDLK_DOWN:down();break;case SDLK_LEFT:left();break;case SDLK_RIGHT:right();break;case SDLK_RETURN:case SDLK_SPACE:activate();break;case SDLK_y:extract_action();break;case SDLK_x:delete_action();break;case SDLK_TAB:screen=SETTINGS;break;case SDLK_r:refresh();strcpy(notice,"BIBLIOTECA ATUALIZADA");break;case SDLK_ESCAPE:case SDLK_BACKSPACE:back_action();break;default:break;}
  if(e.type==SDL_CONTROLLERBUTTONDOWN)switch(e.cbutton.button){case SDL_CONTROLLER_BUTTON_DPAD_UP:up();break;case SDL_CONTROLLER_BUTTON_DPAD_DOWN:down();break;case SDL_CONTROLLER_BUTTON_DPAD_LEFT:left();break;case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:right();break;case SDL_CONTROLLER_BUTTON_A:activate();break;case SDL_CONTROLLER_BUTTON_B:if(screen==LIBRARY)activate();else back_action();break;case SDL_CONTROLLER_BUTTON_Y:extract_action();break;case SDL_CONTROLLER_BUTTON_X:delete_action();break;case SDL_CONTROLLER_BUTTON_START:case SDL_CONTROLLER_BUTTON_BACK:open_settings();break;default:break;}
  if(e.type==SDL_JOYBUTTONDOWN&&controller==NULL){
   int b=(int)e.jbutton.button;
   if(b==raw_start||b==raw_select)open_settings();
   else if(b==raw_a)activate();
   else if(b==raw_b){if(screen==LIBRARY)activate();else back_action();}
   else if(b==raw_x)delete_action();
   else if(b==raw_y)extract_action();
  }
 }
 render(r);SDL_RenderPresent(r);SDL_Delay(8);}
 if(controller) SDL_GameControllerClose(controller);
 if(joystick)SDL_JoystickClose(joystick);
 destroy_app_icons();
 free(apps);
 SDL_DestroyRenderer(r);
 SDL_DestroyWindow(w);
 SDL_Quit();
 return 0;
}
