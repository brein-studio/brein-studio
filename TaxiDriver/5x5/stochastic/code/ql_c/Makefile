CC ?= cc
AR ?= ar
CFLAGS ?= -O2 -std=c11 -Wall -Wextra -Werror -pedantic
OBJ = graph.o executor.o environment.o policy.o
all: brein_agent qlearning
libenvironment.a: graph.o executor.o environment.o
	$(AR) rcs $@ $^
libpolicy.a: policy.o
	$(AR) rcs $@ $^
libcontroller.a: $(OBJ)
	$(AR) rcs $@ $^
brein_agent: $(OBJ) main.o csv_policy.o
	$(CC) $(CFLAGS) -o $@ $^ -lm
qlearning: $(OBJ) qlearning.o
	$(CC) $(CFLAGS) -o $@ $^ -lm
%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@
clean:
	rm -f *.o brein_agent qlearning libcontroller.a libenvironment.a libpolicy.a
.PHONY: all clean

qlearning.o: training_config.h
