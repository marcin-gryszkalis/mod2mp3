CC      ?= gcc
CFLAGS  ?= -O2 -g
CFLAGS  += -Wall -Wextra
CFLAGS  += $(shell pkg-config --cflags lame 2>/dev/null)
LDLIBS  += -lbass $(shell pkg-config --libs lame 2>/dev/null || echo -lmp3lame)

mod2mp3 : mod2mp3.c
	$(CC) $(CFLAGS) $(LDFLAGS) $< $(LDLIBS) -o $@

clean :
	rm -f mod2mp3

.PHONY : clean
