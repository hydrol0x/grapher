#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <termios.h>
#include <math.h>
#include <stdbool.h>

#define WIDTH_SCALE_FACTOR 2   // These are visual scale factors  
#define HEIGHT_SCALE_FACTOR 1  // These are visual scale factors
#define GX_SCALE .3            // These are graph zoom scale factor             
#define GY_SCALE .1            // These are graph zoom scale factor

#define COORD_WIDTH 25 
#define COORD_HEIGHT 25 
#define TERM_HEIGHT ((COORD_HEIGHT * HEIGHT_SCALE_FACTOR) | 1) // ensure width is scaled correctly and odd
#define TERM_WIDTH ((COORD_WIDTH * WIDTH_SCALE_FACTOR) | 1) // ensure width is scaled correctly and odd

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

#define reset() append("\r",1);down(buf, TERM_HEIGHT+1);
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
    space(buf, (TERM_HEIGHT-1)/2);

    append("\033[38;5;248m", strlen("\033[38;5;248m"));
    for (int i=0; i<TERM_WIDTH; i++) {
        append("_", 1);
    }
    space(buf, (TERM_HEIGHT)/2);

    // cursor is now at bottom left
    forward(buf, (TERM_WIDTH-1)/2);
    for (int i=TERM_HEIGHT; i>0; i--){
        append("|",1);
        up(buf, 1);
        back(buf, 1);
    }
    append("\033[0m",strlen("\033[0m"));
    //reset();
}



void draw(Sb *buf) {
    write(STDOUT_FILENO, buf->items,buf->len);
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

    if (new_x<g.x || new_x>g.x+TERM_WIDTH) return -1;
    if (new_y<g.y || new_y>=g.y+TERM_HEIGHT) return -1;
    *termx=new_x;
    *termy=new_y;
    return 0;
}

void bounding_box( Sb *buf) {
    move(buf, g.x, g.y);
    append("X", 1);
    move(buf, g.x+TERM_WIDTH-1, g.y);
    append("X", 1);
    move(buf, g.x+TERM_WIDTH-1, g.y+TERM_HEIGHT-1);
    append("X", 1);
    move(buf, g.x, g.y+TERM_HEIGHT-1);
    append("X", 1);
    move(buf, ORIGIN);
    append("O", 1);
}

void mark_at(Sb *buf, int x,int y){
    int termx,termy;
    if (getTermCoords(x, y, &termx, &termy)<0) {
     //   printf("Out of bounds (%d, %d)", x,y);
        return; // out of bounds
    }
    move(buf, termx,termy);
    append("∙",3);
}

double round_to_half(double x) {
    // round to nearest 0.5
    return roundf(2.0*x)/2.0;
}


void mark_at_precise(Sb *buf, double x, double y) {
    // ⠁⠂⠄⡀
    int termx, termy;

    int abs_idx = (int)roundf(y*4.0);

    int graph_x = (int)roundf(x);
    int graph_y = (int)floor(abs_idx / 4.0);

    if (getTermCoords(graph_x, graph_y, &termx, &termy) < 0) {
        return; // out of bounds
    }
    
    move(buf, termx, termy);

    int cell_idx = abs_idx % 4;
    if (cell_idx < 0) cell_idx+=4;

    switch (cell_idx) {
        case 0: append("⡀", 3); break;
        case 1: append("⠄", 3); break;
        case 2: append("⠂", 3); break;
        case 3: append("⠁", 3); break;
    }
}

void graph(Sb *buf, double (*f)(double x)) {
    for (double x=-COORD_WIDTH*GX_SCALE/2; x<COORD_HEIGHT*GX_SCALE/2; x+=1*GX_SCALE) {
        double y=f(x);
        mark_at(buf,(int)roundf(x/GX_SCALE),(int)roundf(y/GY_SCALE));
    }
}

void graph_precision(Sb *buf, double (*f)(double x)) {
    for (double x=-COORD_WIDTH*GX_SCALE/2; x<COORD_HEIGHT*GX_SCALE/2; x+=1*GX_SCALE) {
        double y=f(x);
        mark_at_precise(buf,x/GX_SCALE,y/GY_SCALE);
    }
}


void implicit_graph(Sb *buf, bool (*f)(double x, double y)) {
    for (int x=-COORD_WIDTH/2; x<=COORD_WIDTH/2; x++) {
        for (int y=-COORD_HEIGHT/2; y<=COORD_HEIGHT/2; y++) {
            if (f(x,y)) mark_at(buf, roundf(x),roundf(y));
        }
    }
}

void implicit_graph_precision(Sb *buf, bool (*f)(double x, double y)) {
    for (int x=-COORD_WIDTH/2; x<=COORD_WIDTH/2; x++) {
        for (int y=-COORD_HEIGHT/2; y<=COORD_HEIGHT/2; y++) {
            if (f(x,y)) mark_at_precise(buf, x, y);
        }
    }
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

    for (int i=0; i<TERM_HEIGHT;i++){
        write(STDOUT_FILENO, "\n", 1);
    }

    char up_seq[32];
    int len = snprintf(up_seq, sizeof(up_seq), "\033[%dA", TERM_HEIGHT);
    write(STDOUT_FILENO, up_seq, len);

    int x,y;
    if (getCursorPosition(&y, &x)<0) return -1;
    g.x=x;
    g.y=y;
    g.o_x= x + ((TERM_WIDTH-1)/2);
    g.o_y= y + ((TERM_HEIGHT-1)/2);

    return 0;
}

void reset_pos(Sb *buf){
    move(buf, g.x,g.y+TERM_HEIGHT);
}



double f(double x) { return exp(-pow(x,2.0)); }
double f2(double x) { return 2*x; }
#define EPS 1
bool h(double x, double y) { return fabs(9-(x*x + y*y))<=EPS; }
bool k(double x, double y) { return x==-9 || y==-8; }
double linear(double x) { return x;}
int main() {
    printf("\n\r");
    Sb buf={0};
    if (init(&buf)<0) exit(1);
    axes(&buf);
    bounding_box(&buf);
    // implicit_graph(&buf, h);
    // implicit_graph(&buf, k);
    //test_print(&buf, 1, 1);
    graph(&buf, f);
    // graph_precision(&buf, f);
    //graph_precision(&buf, f2);
    reset_pos(&buf);
    draw(&buf);
    printf("\n\r");
    printf("X range: [%f, %f]; Y range: [%f, %f]\n", -COORD_WIDTH*GX_SCALE/2.0, COORD_WIDTH*GX_SCALE/2.0, -COORD_HEIGHT*GY_SCALE/2.0, COORD_HEIGHT*GY_SCALE/2.0);
}
