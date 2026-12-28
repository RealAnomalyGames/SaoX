#include <sao.h>

int main() {
    sao::Game game("My First Game", 800, 600);

    game.framerate = 60;

    game.run();

    return 0;
}
