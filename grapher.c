#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <termios.h>

#define WIDTH  51
#define HEIGHT 11

#define VEC_INIT_CAPACITY 256

typedef struct {
    char *items;
    size_t len;
} Sb;
void sb_append(Sb *buf, const char *string, size_t len) {
    char *new= realloc(buf->items, buf->len + len);

    if (new==NULL) return;
    memcpy(&new[buf->len], string, len);
    buf->items=new;
    buf->len += len;
}

#define append(string,n) sb_append(buf, (string), n)



typedef struct {
    int o_x;
    int o_y;
    int x;
    int y;
    struct termios orig_termios;
} Graph;
Graph g = {0};


void up(Sb *buf, int n) {
    char s[32];
    int len = snprintf(s, sizeof(s), "\033[%dA", n);
    if (len>0) append(s, len);
}

void down(Sb *buf, int n) {
    char s[32];
    int len = snprintf(s, sizeof(s), "\033[%dB", n);
    if (len>0) append(s, len);
}

void forward(Sb *buf, int n) {
    char s[32];
    int len = snprintf(s, sizeof(s), "\033[%dC", n);
    if (len>0) append(s, len);
}

void back(Sb *buf, int n) {
    char s[32];
    int len = snprintf(s, sizeof(s), "\033[%dD", n);
    if (len>0) append(s, len);

}
void move(Sb *buf, int x, int y) {
    char s[32];
    int len = snprintf(s, sizeof(s), "\033[%d;%dH", y,x);
    if (len>0) append(s, len);
}

#define X_0 WIDTH/2
#define Y_0 HEIGHT/2
#define reset() append("\r",1);down(buf, HEIGHT+1);
#define ORIGIN g.o_x, g.o_y 

void print_space(Sb *buf, int n) {
    for (int i=0; i<n; i++){
        append("\n", 1);
    }
}

int getCursorPosition(int *row, int *col) {
  char buf[32];
  unsigned int i = 0;

  if (write(STDOUT_FILENO, "\033[6n", 4) != 4) return -1;

  while (i < sizeof(buf) - 1) {
    if (read(STDIN_FILENO, &buf[i], 1) != 1) break;
    if (buf[i] == 'R') break;
    i++;
  }

  buf[i]='\0';
  if (buf[0] != '\033' || buf[1] != '[' ) return -1;
  if (sscanf(&buf[2], "%d;%d", row, col) != 2) return -1; 

  return 0;
}


void axes(Sb *buf) {
    //move_down(buf, (HEIGHT-1)/2);
    print_space(buf, (HEIGHT-1)/2);
    for (int i=0; i<WIDTH; i++) {
        append("-", 1);
    }
    print_space(buf, (HEIGHT)/2);
    // cursor is now at bottom left
    forward(buf, (WIDTH-1)/2);
    for (int i=HEIGHT; i>0; i--){
        append("|",1);
        up(buf, 1);
        back(buf, 1);
    }
    //reset();
    //append("\r\n",2);
}

int fn(int x){
    return 2;
}

void draw(Sb *buf) {
    printf("%.*s", (int)buf->len, buf->items);
    buf->len=0;
}

void graph(Sb *buf) {
    move(buf, ORIGIN);
    append("0",1);
}

void restore_term(){
    tcsetattr(STDIN_FILENO, TCSANOW, &g.orig_termios);
}

int init(Sb *buf){
    struct termios term;

    if(tcgetattr(STDIN_FILENO, &g.orig_termios) != 0) return -1;
    atexit(restore_term);

    term = g.orig_termios;
    term.c_lflag &= ~(ICANON | ECHO);
    if(tcsetattr(STDIN_FILENO, TCSANOW, &term) != 0) return -1;

    int x,y;
    if (getCursorPosition(&y, &x)<0) return -1;
    g.x=x;
    g.y=y;
    g.o_x= 1 + (WIDTH/2);
    g.o_y= y - (HEIGHT/2);

    return 0;
}

void reset_pos(Sb *buf){
    move(buf, g.x,g.y);
}

int main() {
    Sb buf={0};
    if (init(&buf)<0) exit(1);
    axes(&buf);
    graph(&buf);
    reset_pos(&buf);
    draw(&buf);
}
