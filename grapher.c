#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WIDTH 50
#define HEIGHT 10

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
    int len = snprintf(s, sizeof(s), "\033[%d;%dH", x,y);
    if (len>0) append(s, len);
}
#define reset() append("\r",1);down(buf, HEIGHT+1);

//void move_left(Sb *buf) {
//    char s[32];
//    int len = snprintf(s, sizeof(s), "\033[D");
//    if (len>0) append(s, len);
//}



// void move_next_line(Sb *buf) {
//    printf("\033[%dE", n); 
// }
// 
// void scroll_up(Sb *buf) {
//    printf("\033[%dS", n); 
// }
// 


void print_space(Sb *buf, int n) {
    for (int i=0; i<n; i++){
        append("\n", 1);
    }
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
    reset();
    append("\r\n",3);
}

void draw(Sb *buf) {
    printf("%.*s", (int)buf->len, buf->items);
}

int main() {
    Sb b={0};
    axes(&b);
    draw(&b);
}
