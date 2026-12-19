TARGET=pc
SRCS= *.c ../utils/util.c ../../lji_gfx.c
CFLAGS= -Wall -Wextra -ggdb -D_DEBUG -lvulkan -lSDL3 -lm -I ../.. -I ../utils -I ../external/cglm/include

${TARGET}: ${SRCS} shaders
	cc -o ${TARGET} ${CFLAGS} ${SRCS}

shaders: ./shaders/shader.*
	glslc ./shaders/shader.vert -o ./shaders/vert.spv
	glslc ./shaders/shader.frag -o ./shaders/frag.spv

.PHONY: clean
clean:
	rm ${TARGET} ./shaders/*spv
