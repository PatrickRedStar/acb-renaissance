// время между кадрами окна снаружи, через XDamage: игра ничего не замечает
#include <X11/Xlib.h>
#include <X11/extensions/Xdamage.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <poll.h>
static double now(void){struct timespec t;clock_gettime(CLOCK_REALTIME,&t);return t.tv_sec+t.tv_nsec/1e9;}
int main(int c,char**v){Display*d=XOpenDisplay(0);Window w=strtoul(v[1],0,0);double T=now()+atof(v[2]);int eb,er;if(!d||!XDamageQueryExtension(d,&eb,&er))return 1;
 XDamageCreate(d,w,XDamageReportRawRectangles);XFlush(d);while(now()<T){struct pollfd p={ConnectionNumber(d),POLLIN,0};if(!XPending(d))poll(&p,1,100);while(XPending(d)){XEvent e;XNextEvent(d,&e);if(e.type==eb+XDamageNotify)printf("%.6f\n",now());}}return 0;}
