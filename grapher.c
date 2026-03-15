#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <termios.h>
#include <math.h>

#define WIDTH_SCALE_FACTOR 2
#define HEIGHT_SCALE_FACTOR 1

#define RAW_WIDTH 20 
#define RAW_HEIGHT 20
#define HEIGHT ((RAW_HEIGHT * HEIGHT_SCALE_FACTOR) | 1) // ensure width is scaled correctly and odd
#define WIDTH ((RAW_WIDTH * WIDTH_SCALE_FACTOR) | 1) // ensure width is scaled correctly and odd

#define VEC_INIT_CAPACITY 256

typedef struct {
    char *items;
    size_t len;
} Sb;

void sb_append(Sb *buf, const char *string, size_t len) {
    // TODO: make based on capacity and resize 2x capacity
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

void space(Sb *buf, int n) {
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
    space(buf, (HEIGHT-1)/2);

    for (int i=0; i<WIDTH; i++) {
        append("-", 1);
    }
    space(buf, (HEIGHT)/2);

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

int getTermCoords(int graphx, int graphy, int *termx, int *termy) {
    // range is X: [g.x, g.x+WIDTH]
    //          Y: [g.y, g.y+HEIGHT]
    //          (g.x,g.y) ------------- (g.x+WIDTH, g.y)
    //           |                         | 
    //           |                         |
    //           |                         |
    //  (g.x,g.y+HEIGHT) ------------ (g.x+WIDTH, g.y+HEIGHT)

    // Graph space: 
    // range is X: [-(WIDTH-1)/2, (WIDTH-1)/2]
    // range is Y: [-(HEIGHT-1)/2, (HEIGHT-1)/2]
    
    int new_x = g.o_x+graphx*WIDTH_SCALE_FACTOR;
    int new_y = g.o_y-graphy*HEIGHT_SCALE_FACTOR;

    if (new_x<g.x || new_x>g.x+WIDTH) return -1;
    if (new_y<g.y || new_y>g.y+HEIGHT) return -1;
    *termx=new_x;
    *termy=new_y;
    return 0;
}

void bounding_box( Sb *buf) {
    move(buf, g.x, g.y);
    append("X", 1);
    move(buf, g.x+WIDTH-1, g.y);
    append("X", 1);
    move(buf, g.x+WIDTH-1, g.y+HEIGHT-1);
    append("X", 1);
    move(buf, g.x, g.y+HEIGHT-1);
    append("X", 1);
    move(buf, ORIGIN);
    append("O", 1);
}

void test_print(Sb *buf, int x,int y){
    int termx,termy;
    getTermCoords(x, y, &termx, &termy);
    move(buf, termx,termy);
    append("*",1);
}
void graph(Sb *buf) {
    move(buf, ORIGIN);
    append("0",1);
    for (int x=0; x<WIDTH/2; x++) {
        int y=x;
        if (y>HEIGHT) continue;
        up(buf,y);
        append("*",1);
    }
    append("&",1);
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

    for (int i=0; i<HEIGHT;i++){
        write(STDOUT_FILENO, "\n", 1);
    }

    char up_seq[32];
    int len = snprintf(up_seq, sizeof(up_seq), "\033[%dA", HEIGHT);
    write(STDOUT_FILENO, up_seq, len);

    int x,y;
    if (getCursorPosition(&y, &x)<0) return -1;
    g.x=x;
    g.y=y;
    g.o_x= x + ((WIDTH-1)/2);
    g.o_y= y + ((HEIGHT-1)/2);

    return 0;
}

void reset_pos(Sb *buf){
    move(buf, g.x,g.y+HEIGHT);
}

int main() {
    printf("\n\r");
    Sb buf={0};
    if (init(&buf)<0) exit(1);
    axes(&buf);
    //graph(&buf);
    bounding_box(&buf);
    //test_print(&buf, 1, 1);
    for (int x=-RAW_WIDTH/2; x<RAW_WIDTH/2; x++){
        int y = 1*x;
        test_print(&buf, x, y);
    }
    reset_pos(&buf);
    draw(&buf);
    printf("\n\r");
}
