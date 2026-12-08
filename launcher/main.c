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
#define W 640
#define H 480
#define VISIBLE 5
typedef struct { char name[256],slug[128],type[8]; unsigned long long bytes; int extracted; } App;
typedef struct { Uint8 bg[3],panel[3],panel2[3],accent[3],fg[3],muted[3],good[3],warn[3],bad[3]; } Palette;
static const Palette palettes[2]={
 {{10,13,22},{19,25,39},{30,40,59},{255,126,44},{242,246,253},{137,155,180},{88,215,145},{255,190,82},{255,103,112}},
 {{8,18,28},{14,32,47},{20,45,64},{52,190,220},{237,248,252},{130,166,184},{88,215,160},{255,196,92},{255,110,120}}
};
enum { LIBRARY,DETAILS,DELETE_SCREEN,SETTINGS };
enum { DELETE_ORIGINAL,DELETE_EXTRACTED,DELETE_BOTH };
static App *apps;
static size_t app_count,app_capacity;
static int selected,offset,screen,delete_choice,theme_id,running=1;
static char notice[128]="COPIE APK / XAPK / APKM PARA A PASTA APK";
static SDL_GameController *controller;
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
static const Palette *P(void){return &palettes[theme_id?1:0];}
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
static App*current(void){return selected>=0&&(size_t)selected<app_count?&apps[selected]:NULL;}
static void refresh(void){
 DIR*d=opendir("./apk");struct dirent*e;app_count=0;
 if(!d){mkdir("./apk",0755);d=opendir("./apk");}
 if(!d){strcpy(notice,"NAO FOI POSSIVEL ABRIR APK/");return;}
 while((e=readdir(d))!=NULL){struct stat st;char p[320];if(!safe_name(e->d_name)||!supported(e->d_name))continue;
  if(snprintf(p,sizeof(p),"./apk/%s",e->d_name)>=(int)sizeof(p)||lstat(p,&st)!=0||!S_ISREG(st.st_mode))continue;
  if(app_count==app_capacity){size_t n=app_capacity?app_capacity*2:16;App*q=(App*)realloc(apps,n*sizeof(*apps));if(!q){strcpy(notice,"MEMORIA INSUFICIENTE");break;}apps=q;app_capacity=n;}
  App*a=&apps[app_count++];memset(a,0,sizeof(*a));snprintf(a->name,sizeof(a->name),"%s",e->d_name);slugify(e->d_name,a->slug);
  a->bytes=(unsigned long long)st.st_size;strcpy(a->type,suffix(e->d_name,".xapk")?"XAPK":suffix(e->d_name,".apkm")?"APKM":suffix(e->d_name,".apks")?"APKS":"APK");a->extracted=marked(a->slug);
 }
 closedir(d);qsort(apps,app_count,sizeof(*apps),cmp_app);if(!app_count)selected=offset=0;else if((size_t)selected>=app_count)selected=(int)app_count-1;
 if(selected<offset) offset=selected;
 if(selected>=offset+VISIBLE) offset=selected-VISIBLE+1;
 if(offset<0) offset=0;
}
static void load_theme(void){FILE*f=fopen("./theme.cfg","r");int v=0;if(f){if(fscanf(f,"%d",&v)==1&&(v==0||v==1))theme_id=v;fclose(f);}}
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
static void header(SDL_Renderer*r,const char*sub){const Palette*p=P();box(r,0,0,W,H,p->bg);box(r,0,0,W,62,p->panel);txt(r,22,14,"DARK",3,p->fg,-1);txt(r,100,14,"LOADER",3,p->accent,-1);txt(r,23,47,sub,1,p->muted,-1);box(r,22,68,596,2,p->panel2);}
static void footer(SDL_Renderer*r,const char*keys){const Palette*p=P();box(r,16,414,608,49,p->panel);outline(r,16,414,608,49,p->panel2);fit(r,26,422,keys,1,p->fg,588);fit(r,26,441,notice,1,p->muted,588);}
static void badge(SDL_Renderer*r,const App*a,int x,int y){const Palette*p=P();if(a->extracted){box(r,x,y,84,16,p->good);txt(r,x+5,y+5,"EXTRAIDO",1,p->bg,-1);}else{box(r,x,y,102,16,p->warn);txt(r,x+4,y+5,"NAO EXTRAIDO",1,p->bg,-1);}}
static void library(SDL_Renderer*r){
 const Palette*p=P();char total[32];header(r,"BIBLIOTECA DE APLICATIVOS");snprintf(total,sizeof(total),"%lu APPS",(unsigned long)app_count);txt(r,546,29,total,1,p->muted,-1);
 box(r,16,82,394,320,p->panel);outline(r,16,82,394,320,p->panel2);box(r,422,82,202,320,p->panel);outline(r,422,82,202,320,p->panel2);txt(r,30,96,"SEUS APLICATIVOS",1,p->accent,-1);
 if(!app_count){txt(r,42,170,"NENHUM APK ENCONTRADO",1,p->fg,-1);txt(r,42,193,"COLOQUE ARQUIVOS EM",1,p->muted,-1);txt(r,42,211,"DARKLOADER/APK/",1,p->accent,-1);txt(r,42,254,"APK XAPK APKM APKS",1,p->muted,-1);txt(r,42,290,"Y ATUALIZA A BIBLIOTECA",1,p->fg,-1);}
 else for(int row=0;row<VISIBLE;row++){size_t i=(size_t)(offset+row);int y=119+row*54;if(i>=app_count)break;App*a=&apps[i];if((int)i==selected){box(r,24,y-8,378,47,p->panel2);outline(r,24,y-8,378,47,p->accent);}box(r,34,y,30,30,(int)i==selected?p->accent:p->bg);txt(r,38,y+11,a->type,1,(int)i==selected?p->bg:p->muted,5);fit(r,74,y+1,a->name,1,p->fg,245);badge(r,a,74,y+20);char sz[24];snprintf(sz,sizeof(sz),"%.1f MB",(double)a->bytes/1048576.0);txt(r,310,y+24,sz,1,p->muted,14);}
 if(app_count>VISIBLE){char page[32];unsigned long shown_page=(unsigned long)(selected+1);unsigned long shown_total=(unsigned long)app_count;if(shown_page>9999999UL)shown_page=9999999UL;if(shown_total>9999999UL)shown_total=9999999UL;snprintf(page,sizeof(page),"%lu / %lu",shown_page,shown_total);txt(r,350,390,page,1,p->muted,-1);}
 App*a=current();if(a){txt(r,437,98,"SELECIONADO",1,p->accent,-1);fit(r,437,125,a->name,1,p->fg,170);txt(r,437,149,a->type,1,p->muted,-1);badge(r,a,437,174);txt(r,437,218,"A DETALHES",1,p->fg,-1);txt(r,437,242,"Y EXTRAIR",1,p->accent,-1);txt(r,437,266,"X APAGAR",1,p->bad,-1);txt(r,437,312,nextos_runtime_is_ready()?"TITAN PRONTO":"TITAN AUSENTE",1,nextos_runtime_is_ready()?p->good:p->warn,-1);}
 else{txt(r,437,124,"COPIE SEUS APKs",1,p->fg,-1);txt(r,437,148,"PARA DARKLOADER",1,p->muted,-1);txt(r,437,172,"NA PASTA APK",1,p->accent,-1);txt(r,437,230,"VARIOS APPS",1,p->fg,-1);txt(r,437,250,"NA MESMA PASTA",1,p->muted,-1);}
 footer(r,"A DETALHES   Y EXTRAIR   X APAGAR   START TEMAS   B SAIR");
}
static void details(SDL_Renderer*r){const Palette*p=P();App*a=current();char size[48];if(!a){screen=LIBRARY;return;}header(r,"DETALHES DO APLICATIVO");box(r,24,91,592,306,p->panel);outline(r,24,91,592,306,p->panel2);box(r,45,117,72,72,p->accent);txt(r,58,144,a->type,2,p->bg,5);fit(r,139,123,a->name,2,p->fg,455);badge(r,a,140,158);snprintf(size,sizeof(size),"TAMANHO %.1f MB",(double)a->bytes/1048576.0);txt(r,140,188,size,1,p->muted,-1);txt(r,46,232,"ARQUIVO ORIGINAL",1,p->muted,-1);fit(r,46,250,a->name,1,p->fg,540);txt(r,46,286,a->extracted?"CONTEUDO EXTRAIDO":"AINDA NAO EXTRAIDO",1,a->extracted?p->good:p->warn,-1);txt(r,46,319,nextos_runtime_is_ready()?"TITAN DISPONIVEL":"TITAN AINDA NAO INTEGRADO",1,nextos_runtime_is_ready()?p->good:p->warn,-1);footer(r,"A JOGAR   Y EXTRAIR   X APAGAR   B VOLTAR");}
static void delete_screen(SDL_Renderer*r){const Palette*p=P();App*a=current();const char*opts[]={"APK ORIGINAL","ARQUIVOS EXTRAIDOS","TUDO DESTE APP"};if(!a){screen=LIBRARY;return;}header(r,"CONFIRMAR EXCLUSAO");box(r,35,95,570,300,p->panel);outline(r,35,95,570,300,p->bad);fit(r,55,120,a->name,2,p->fg,520);txt(r,55,158,"O QUE DESEJA APAGAR?",1,p->warn,-1);for(int i=0;i<3;i++){int y=201+i*43;if(i==delete_choice){box(r,51,y-8,538,34,p->panel2);outline(r,51,y-8,538,34,p->bad);}txt(r,69,y,opts[i],1,i==delete_choice?p->fg:p->muted,-1);}footer(r,"A CONFIRMAR   B CANCELAR   CIMA / BAIXO ESCOLHE");}
static void settings(SDL_Renderer*r){const Palette*p=P();char total[24];header(r,"PERSONALIZAR DARK LOADER");box(r,25,92,590,300,p->panel);outline(r,25,92,590,300,p->panel2);txt(r,48,122,"TEMA VISUAL",1,p->muted,-1);box(r,48,148,250,64,p->panel2);outline(r,48,148,250,64,p->accent);txt(r,66,173,theme_id?"OCEANO":"MAGMA",2,p->accent,-1);txt(r,48,246,"A TROCAR TEMA",1,p->fg,-1);txt(r,48,285,"APLICATIVOS",1,p->muted,-1);snprintf(total,sizeof(total),"%lu",(unsigned long)app_count);txt(r,48,306,total,2,p->fg,-1);txt(r,350,122,"MOTOR",1,p->muted,-1);fit(r,350,151,nextos_runtime_status(),1,nextos_runtime_is_ready()?p->good:p->warn,235);txt(r,350,205,"PASTA DOS APKs",1,p->muted,-1);txt(r,350,228,"./APK/",2,p->fg,-1);txt(r,350,272,"PASTA EXTRAIDA",1,p->muted,-1);txt(r,350,295,"./EXTRACTED/",2,p->fg,-1);footer(r,"A TROCAR TEMA   Y ATUALIZAR LISTA   B VOLTAR");}
static void up(void){if(screen==DELETE_SCREEN){if(delete_choice>0)delete_choice--;return;}if(screen!=LIBRARY||selected<=0)return;selected--;if(selected<offset)offset=selected;}
static void down(void){if(screen==DELETE_SCREEN){if(delete_choice<DELETE_BOTH)delete_choice++;return;}if(screen!=LIBRARY||(size_t)(selected+1)>=app_count)return;selected++;if(selected>=offset+VISIBLE)offset=selected-VISIBLE+1;}
static void activate(void){if(screen==LIBRARY){if(current())screen=DETAILS;}else if(screen==DETAILS)launch_app();else if(screen==DELETE_SCREEN)delete_app();else{theme_id=!theme_id;save_theme();strcpy(notice,"TEMA ATUALIZADO");}}
static void extract_action(void){if(screen==LIBRARY||screen==DETAILS)extract_app();else if(screen==SETTINGS){refresh();strcpy(notice,"BIBLIOTECA ATUALIZADA");}}
static void delete_action(void){if((screen==LIBRARY||screen==DETAILS)&&current()){delete_choice=DELETE_ORIGINAL;screen=DELETE_SCREEN;}}
static void back_action(void){if(screen==LIBRARY)running=0;else if(screen==DELETE_SCREEN)screen=DETAILS;else screen=LIBRARY;}
static void render(SDL_Renderer*r){if(screen==LIBRARY)library(r);else if(screen==DETAILS)details(r);else if(screen==DELETE_SCREEN)delete_screen(r);else settings(r);}
int main(void){
 int capture=getenv("DARKLOADER_CAPTURE")!=NULL;
 if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMECONTROLLER|SDL_INIT_EVENTS)!=0){fprintf(stderr,"SDL_Init: %s\n",SDL_GetError());return 1;}
 SDL_Window*w=SDL_CreateWindow("DARK LOADER",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,W,H,capture?SDL_WINDOW_HIDDEN:SDL_WINDOW_FULLSCREEN_DESKTOP);
 if(!w){fprintf(stderr,"SDL_CreateWindow: %s\n",SDL_GetError());SDL_Quit();return 1;}
 SDL_Renderer*r=SDL_CreateRenderer(w,-1,capture?SDL_RENDERER_SOFTWARE:(SDL_RENDERER_ACCELERATED|SDL_RENDERER_PRESENTVSYNC));
 if(!r)r=SDL_CreateRenderer(w,-1,SDL_RENDERER_SOFTWARE);
 if(!r){SDL_DestroyWindow(w);SDL_Quit();return 1;}
 SDL_RenderSetLogicalSize(r,W,H);mkdir("./apk",0755);mkdir("./extracted",0755);mkdir("./runtime",0755);mkdir("./logs",0755);load_theme();refresh();
 if(SDL_NumJoysticks()>0&&SDL_IsGameController(0))controller=SDL_GameControllerOpen(0);
 if(capture){mkdir("./screenshots",0755);SDL_Surface*s=SDL_CreateRGBSurfaceWithFormat(0,W,H,32,SDL_PIXELFORMAT_ARGB8888);if(!s)return 2;render(r);SDL_RenderPresent(r);int ok=SDL_RenderReadPixels(r,NULL,SDL_PIXELFORMAT_ARGB8888,s->pixels,s->pitch)==0&&SDL_SaveBMP(s,"./screenshots/01-library.bmp")==0;screen=SETTINGS;render(r);SDL_RenderPresent(r);ok=ok&&SDL_RenderReadPixels(r,NULL,SDL_PIXELFORMAT_ARGB8888,s->pixels,s->pitch)==0&&SDL_SaveBMP(s,"./screenshots/02-settings.bmp")==0;SDL_FreeSurface(s);if(controller)SDL_GameControllerClose(controller);SDL_DestroyRenderer(r);SDL_DestroyWindow(w);SDL_Quit();return ok?0:1;}
 while(running){SDL_Event e;while(SDL_PollEvent(&e)){if(e.type==SDL_QUIT)running=0;
  if(e.type==SDL_KEYDOWN)switch(e.key.keysym.sym){case SDLK_UP:case SDLK_LEFT:up();break;case SDLK_DOWN:case SDLK_RIGHT:down();break;case SDLK_RETURN:case SDLK_SPACE:activate();break;case SDLK_y:extract_action();break;case SDLK_x:delete_action();break;case SDLK_TAB:screen=SETTINGS;break;case SDLK_r:refresh();strcpy(notice,"BIBLIOTECA ATUALIZADA");break;case SDLK_ESCAPE:case SDLK_BACKSPACE:back_action();break;default:break;}
  if(e.type==SDL_CONTROLLERBUTTONDOWN)switch(e.cbutton.button){case SDL_CONTROLLER_BUTTON_DPAD_UP:case SDL_CONTROLLER_BUTTON_DPAD_LEFT:up();break;case SDL_CONTROLLER_BUTTON_DPAD_DOWN:case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:down();break;case SDL_CONTROLLER_BUTTON_A:activate();break;case SDL_CONTROLLER_BUTTON_B:back_action();break;case SDL_CONTROLLER_BUTTON_Y:extract_action();break;case SDL_CONTROLLER_BUTTON_X:delete_action();break;case SDL_CONTROLLER_BUTTON_START:screen=screen==SETTINGS?LIBRARY:SETTINGS;break;case SDL_CONTROLLER_BUTTON_BACK:refresh();strcpy(notice,"BIBLIOTECA ATUALIZADA");break;default:break;}
 }
 render(r);SDL_RenderPresent(r);SDL_Delay(8);}
 if(controller) SDL_GameControllerClose(controller);
 free(apps);
 SDL_DestroyRenderer(r);
 SDL_DestroyWindow(w);
 SDL_Quit();
 return 0;
}
