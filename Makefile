CC=clang
CFLAGS=-Wall -g

LIBRARY=libmythreads.a
SOURCES=mythreads.c threadStructs.c
OBJECTS=$(SOURCES:.c=.o)

all: $(LIBRARY)
	@rm -f $(OBJECTS)

$(LIBRARY): $(OBJECTS)
	ar rcs $(LIBRARY) $(OBJECTS)

%.o: %.c mythreads.h threadStructs.h
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(LIBRARY) $(OBJECTS)