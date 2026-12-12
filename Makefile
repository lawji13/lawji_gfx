TARGET=gfx
SRCS=*c
CFLAGS= -Wall -Wextra -ggdb -D_DEBUG -lvulkan -lSDL3

${TARGET}: ${SRCS}
	cc -o ${TARGET} ${CFLAGS} ${SRCS}

.PHONY: clean
clean:
	rm ${TARGET}
