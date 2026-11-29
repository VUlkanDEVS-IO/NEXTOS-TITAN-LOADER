#include <SDL2/SDL.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "runtime_adapter.h"

#define W 640
#define H 480

enum { SCREEN_HOME, SCREEN_GAME, SCREEN_SETTINGS };

static void color(SDL_Renderer *r, Uint8 red, Uint8 green, Uint8 blue, Uint8 alpha) {
    SDL_SetRenderDrawColor(r, red, green, blue, alpha);
}
static void rect(SDL_Renderer *r, int x, int y, int w, int h,
                 Uint8 red, Uint8 green, Uint8 blue, Uint8 alpha) {
    SDL_Rect q = {x,y,w,h}; color(r,red,green,blue,alpha); SDL_RenderFillRect(r,&q);
}
static void outline(SDL_Renderer *r, int x, int y, int w, int h,
                    Uint8 red, Uint8 green, Uint8 blue, Uint8 alpha) {
    SDL_Rect q = {x,y,w,h}; color(r,red,green,blue,alpha); SDL_RenderDrawRect(r,&q);
}

/* Built-in 5x7 bitmap font: keeps the first launcher build asset-free. */
static void glyph(char c, uint8_t p[7]) {
    static const uint8_t z[7]={0,0,0,0,0,0,0}; const uint8_t *g=z;
    static const uint8_t A[7]={14,17,17,31,17,17,17}, B[7]={30,17,17,30,17,17,30};
    static const uint8_t C[7]={14,17,16,16,16,17,14}, D[7]={30,17,17,17,17,17,30};
    static const uint8_t E[7]={31,16,16,30,16,16,31}, F[7]={31,16,16,30,16,16,16};
    static const uint8_t G[7]={14,17,16,23,17,17,15}, Hh[7]={17,17,17,31,17,17,17};
    static const uint8_t I[7]={14,4,4,4,4,4,14}, J[7]={7,2,2,2,18,18,12};
    static const uint8_t K[7]={17,18,20,24,20,18,17}, L[7]={16,16,16,16,16,16,31};
    static const uint8_t M[7]={17,27,21,21,17,17,17}, N[7]={17,25,21,19,17,17,17};
    static const uint8_t O[7]={14,17,17,17,17,17,14}, P[7]={30,17,17,30,16,16,16};
    static const uint8_t Q[7]={14,17,17,17,21,18,13}, R[7]={30,17,17,30,20,18,17};
    static const uint8_t S[7]={15,16,16,14,1,1,30}, T[7]={31,4,4,4,4,4,4};
    static const uint8_t U[7]={17,17,17,17,17,17,14}, V[7]={17,17,17,17,17,10,4};
    static const uint8_t Ww[7]={17,17,17,21,21,21,10}, X[7]={17,17,10,4,10,17,17};
    static const uint8_t Y[7]={17,17,10,4,4,4,4}, Z[7]={31,1,2,4,8,16,31};
    static const uint8_t n0[7]={14,17,19,21,25,17,14}, n1[7]={4,12,4,4,4,4,14};
    static const uint8_t n2[7]={14,17,1,2,4,8,31}, n3[7]={30,1,1,14,1,1,30};
    static const uint8_t n4[7]={2,6,10,18,31,2,2}, n5[7]={31,16,16,30,1,1,30};
    static const uint8_t n6[7]={14,16,16,30,17,17,14}, n7[7]={31,1,2,4,8,8,8};
    static const uint8_t n8[7]={14,17,17,14,17,17,14}, n9[7]={14,17,17,15,1,1,14};
    switch(c) {
        case 'A':g=A;break;case 'B':g=B;break;case 'C':g=C;break;case 'D':g=D;break;
        case 'E':g=E;break;case 'F':g=F;break;case 'G':g=G;break;case 'H':g=Hh;break;
        case 'I':g=I;break;case 'J':g=J;break;case 'K':g=K;break;case 'L':g=L;break;
        case 'M':g=M;break;case 'N':g=N;break;case 'O':g=O;break;case 'P':g=P;break;
        case 'Q':g=Q;break;case 'R':g=R;break;case 'S':g=S;break;case 'T':g=T;break;
        case 'U':g=U;break;case 'V':g=V;break;case 'W':g=Ww;break;case 'X':g=X;break;
        case 'Y':g=Y;break;case 'Z':g=Z;break;
        case '0':g=n0;break;case '1':g=n1;break;case '2':g=n2;break;case '3':g=n3;break;
        case '4':g=n4;break;case '5':g=n5;break;case '6':g=n6;break;case '7':g=n7;break;
        case '8':g=n8;break;case '9':g=n9;break;default:break;
    }
    memcpy(p,g,7);
}
static void text(SDL_Renderer *r,int x,int y,const char *s,int scale,
                 Uint8 red,Uint8 green,Uint8 blue) {
    color(r,red,green,blue,255);
    for(;*s;++s,x+=6*scale) {
        uint8_t rows[7]; glyph(*s,rows);
        for(int yy=0;yy<7;++yy) for(int xx=0;xx<5;++xx)
            if(rows[yy]&(1u<<(4-xx))) {
                SDL_Rect px={x+xx*scale,y+yy*scale,scale,scale}; SDL_RenderFillRect(r,&px);
            }
    }
}
static void header(SDL_Renderer *r,const char *section) {
    rect(r,0,0,W,H,10,13,24,255); rect(r,0,0,W,72,17,23,42,255);
    text(r,24,18,"NEXTOS",4,235,240,255);
    text(r,224,24,"TITAN LOADER",2,93,210,255);
    rect(r,24,91,592,2,42,57,83,255);
    text(r,28,112,section,2,173,190,215);
}
static void footer(SDL_Renderer *r,const char *line1,const char *line2) {
    rect(r,28,358,584,78,17,24,41,255); outline(r,28,358,584,78,43,59,83,255);
    text(r,44,374,line1,1,205,218,238); text(r,44,399,line2,1,139,160,190);
    text(r,28,454,"NEXTOS  /  R36S  /  ARMHF",1,93,117,149);
}
static void render_home(SDL_Renderer *r,int selected) {
    header(r,"SELECT GAME");
    const int xs[2]={28,326}; const char *names[2]={"CLASH ROYALE","BRAWL STARS"};
    const char *sub[2]={"OFFICIAL ONLINE APK","OFFICIAL ONLINE APK"};
    for(int i=0;i<2;++i) {
        int x=xs[i],y=154;
        rect(r,x,y,286,180,22,31,53,255);
        outline(r,x,y,286,180,selected==i?65:49,selected==i?190:67,selected==i?255:91,255);
        rect(r,x+16,y+16,52,52,i==0?44:25,i==0?93:104,i==0?190:174,255);
        text(r,x+29,y+37,i==0?"C":"B",3,255,255,255);
        text(r,x+16,y+88,names[i],2,245,248,255);
        text(r,x+16,y+118,sub[i],1,145,164,190);
        text(r,x+16,y+145,"RUNTIME NEEDED",1,255,190,95);
    }
    footer(r,"A DETAILS    START LAUNCH CHECK","D PAD SELECT   SELECT SETTINGS");
}
static void render_game(SDL_Renderer *r,int selected) {
    header(r,selected==0?"CLASH ROYALE":"BRAWL STARS");
    text(r,40,160,"OFFICIAL ANDROID APP",2,240,244,255);
    text(r,40,198,"ONLINE SERVICES REQUIRED",1,140,170,205);
    rect(r,40,232,560,2,42,57,83,255);
    text(r,40,256,nextos_runtime_status(),1,255,190,95);
    text(r,40,282,"GAME LAUNCH: DISABLED",1,255,130,130);
    text(r,40,318,"NO APK OR GAME DATA WAS MODIFIED",1,140,170,205);
    footer(r,"A CHECK COMPATIBILITY   B BACK","START DOES NOT BYPASS GAME SECURITY");
}
static void render_settings(SDL_Renderer *r,int pad_open) {
    header(r,"CONTROLS AND SYSTEM");
    text(r,40,158,"INPUT BACKEND: SDL2 GAMEPAD",1,235,240,255);
    text(r,40,190,pad_open?"CONTROLLER: DETECTED":"CONTROLLER: NOT DETECTED",1,145,205,255);
    text(r,40,232,"VIRTUAL TOUCH: NOT IMPLEMENTED",1,255,190,95);
    text(r,40,264,"GRAPHICS: SDL RENDERER AUTO",1,235,240,255);
    text(r,40,296,"ANDROID RUNTIME: NOT AVAILABLE",1,255,130,130);
    footer(r,"B BACK TO GAME LIST","SETTINGS ARE READ ONLY IN THIS BUILD");
}
static void request_launch(int selected) {
    const char *game_id = selected == 0 ? "clash-royale" : "brawl-stars";
    char reason[256];
    int result = nextos_runtime_launch(game_id, reason, sizeof(reason));
    fprintf(stderr, "[NEXTOS] %s (code %d)\n", reason, result);
}

int main(int argc,char **argv) {
    (void)argc;(void)argv;
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMECONTROLLER|SDL_INIT_EVENTS)!=0) {
        fprintf(stderr,"SDL_Init: %s\n",SDL_GetError()); return 1;
    }
    SDL_Window *win=SDL_CreateWindow("NEXTOS TITAN LOADER",SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,W,H,SDL_WINDOW_FULLSCREEN_DESKTOP);
    if(!win){fprintf(stderr,"SDL_CreateWindow: %s\n",SDL_GetError());SDL_Quit();return 1;}
    SDL_Renderer *ren=SDL_CreateRenderer(win,-1,SDL_RENDERER_ACCELERATED|SDL_RENDERER_PRESENTVSYNC);
    if(!ren)ren=SDL_CreateRenderer(win,-1,SDL_RENDERER_SOFTWARE);
    if(!ren){fprintf(stderr,"SDL_CreateRenderer: %s\n",SDL_GetError());SDL_DestroyWindow(win);SDL_Quit();return 1;}
    SDL_GameController *pad=NULL;
    if(SDL_NumJoysticks()>0&&SDL_IsGameController(0))pad=SDL_GameControllerOpen(0);
    int selected=0,screen=SCREEN_HOME,running=1;
    while(running) {
        SDL_Event e;
        while(SDL_PollEvent(&e)) {
            if(e.type==SDL_QUIT)running=0;
            if(e.type==SDL_KEYDOWN) {
                switch(e.key.keysym.sym) {
                    case SDLK_LEFT:case SDLK_UP:if(screen==SCREEN_HOME) { selected=0; }
                        break;
                    case SDLK_RIGHT:case SDLK_DOWN:if(screen==SCREEN_HOME) { selected=1; }
                        break;
                    case SDLK_TAB:screen=SCREEN_SETTINGS;break;
                    case SDLK_ESCAPE:case SDLK_BACKSPACE:
                        if(screen==SCREEN_HOME)running=0;else screen=SCREEN_HOME;break;
                    case SDLK_RETURN:case SDLK_SPACE:
                        if(screen==SCREEN_HOME)screen=SCREEN_GAME;
                        else if(screen==SCREEN_GAME)
                            request_launch(selected);
                        break;
                    default:break;
                }
            }
            if(e.type==SDL_CONTROLLERBUTTONDOWN) {
                switch(e.cbutton.button) {
                    case SDL_CONTROLLER_BUTTON_DPAD_LEFT:case SDL_CONTROLLER_BUTTON_DPAD_UP:
                        if(screen==SCREEN_HOME) { selected=0; }
                        break;
                    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
                        if(screen==SCREEN_HOME) { selected=1; }
                        break;
                    case SDL_CONTROLLER_BUTTON_BACK:screen=SCREEN_SETTINGS;break;
                    case SDL_CONTROLLER_BUTTON_B:
                        if(screen==SCREEN_HOME)running=0;else screen=SCREEN_HOME;break;
                    case SDL_CONTROLLER_BUTTON_A:
                        if(screen==SCREEN_HOME)screen=SCREEN_GAME;
                        else if(screen==SCREEN_GAME)
                            request_launch(selected);
                        break;
                    case SDL_CONTROLLER_BUTTON_START:
                        if(screen==SCREEN_HOME)screen=SCREEN_GAME;
                        else if(screen==SCREEN_GAME)
                            request_launch(selected);
                        break;
                    default:break;
                }
            }
        }
        if(screen==SCREEN_HOME)render_home(ren,selected);
        else if(screen==SCREEN_GAME)render_game(ren,selected);
        else render_settings(ren,pad!=NULL);
        SDL_RenderPresent(ren);SDL_Delay(8);
    }
    if(pad)SDL_GameControllerClose(pad);
    SDL_DestroyRenderer(ren);SDL_DestroyWindow(win);SDL_Quit();return 0;
}
