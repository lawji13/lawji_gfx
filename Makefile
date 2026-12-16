TARGET=gfx
SRCS=examples/main.c examples/util.c lji_gfx.c
CFLAGS= -Wall -Wextra -ggdb -D_DEBUG -lvulkan -lSDL3

${TARGET}: ${SRCS} shaders
	cc -o ${TARGET} ${CFLAGS} ${SRCS}

shaders: examples/shaders/shader.*
	glslc examples/shaders/shader.vert -o examples/shaders/vert.spv
	glslc examples/shaders/shader.frag -o examples/shaders/frag.spv

.PHONY: clean
clean:
	rm ${TARGET} ./examples/shaders/*spv
