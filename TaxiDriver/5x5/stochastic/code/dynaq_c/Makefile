CC ?= cc
AR ?= ar
CFLAGS ?= -O2 -std=c11 -Wall -Wextra -Werror -pedantic
OBJ = graph.o executor.o environment.o policy.o
all: brein_agent dynaq
libenvironment.a: graph.o executor.o environment.o
	$(AR) rcs $@ $^
libpolicy.a: policy.o
	$(AR) rcs $@ $^
libcontroller.a: $(OBJ)
	$(AR) rcs $@ $^
brein_agent: $(OBJ) main.o csv_policy.o
	$(CC) $(CFLAGS) -o $@ $^ -lm
ifneq (dynaq,)
dynaq.o: training_config.h dynaq.h environment.h executor.h graph.h graph_fingerprint.h
dynaq: $(OBJ) dynaq.o
	$(CC) $(CFLAGS) -o $@ $^ -lm
endif
%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@
clean:
	rm -f *.o brein_agent brein_agent.exe dynaq $(addsuffix .exe,dynaq) libcontroller.a libenvironment.a libpolicy.a
.PHONY: all clean
