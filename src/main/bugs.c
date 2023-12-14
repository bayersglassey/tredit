#include <stdio.h>

#include <SDL2/SDL.h>

#include "../grid.h"


static void print_help(FILE *file) {
    fprintf(file,
        "Options:\n"
        "   -h   --help           Shows this message\n"
        "   -F                    Fullscreen mode\n"
        "   -FD                   Software simulated fullscreen mode\n"
    );
}


int main(int n_args, char **args) {

    int window_width = 640;
    int window_height = 400;
    int window_flags = 0;
    int renderer_flags = 0;

    for (int arg_i = 1; arg_i < n_args; arg_i++) {
        char *arg = args[arg_i];
        if (!strcmp(arg, "-F")) {
            window_flags |= SDL_WINDOW_FULLSCREEN;
        } else if (!strcmp(arg, "-FD")) {
            window_flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
        } else if (!strcmp(arg, "-h") || !strcmp(arg, "--help")) {
            print_help(stdout);
            exit(0);
        } else {
            fprintf(stderr, "Unrecognized option: %s\n\n", arg);
            print_help(stderr);
            exit(1);
        }
    }

	if (SDL_Init(SDL_INIT_VIDEO) < 0) {
		fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
		exit(1);
	}

	SDL_Window *window = SDL_CreateWindow(
        "bugs",
        SDL_WINDOWPOS_UNDEFINED,
        SDL_WINDOWPOS_UNDEFINED,
        window_width,
        window_height,
        window_flags);
	if (!window) {
		fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError());
		exit(1);
	}

    SDL_Renderer *renderer = SDL_CreateRenderer(
        window,
        -1,
        renderer_flags);
	if (!renderer) {
		fprintf(stderr, "SDL_CreateRenderer: %s\n", SDL_GetError());
		exit(1);
	}

    printf("OK!\n");
    return 0;
}
