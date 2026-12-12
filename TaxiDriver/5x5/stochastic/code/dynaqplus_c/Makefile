CC ?= cc
AR ?= ar
CFLAGS ?= -O2 -std=c11 -Wall -Wextra -Werror -pedantic
OBJ = graph.o executor.o environment.o policy.o
all: brein_agent dynaqplus
libenvironment.a: graph.o executor.o environment.o
	$(AR) rcs $@ $^
libpolicy.a: policy.o
	$(AR) rcs $@ $^
libcontroller.a: $(OBJ)
	$(AR) rcs $@ $^
brein_agent: $(OBJ) main.o csv_policy.o
	$(CC) $(CFLAGS) -o $@ $^ -lm
ifneq (dynaqplus,)
dynaqplus.o: training_config.h dynaq.h environment.h executor.h graph.h graph_fingerprint.h
dynaqplus: $(OBJ) dynaqplus.o
	$(CC) $(CFLAGS) -o $@ $^ -lm
endif
%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@
clean:
	rm -f *.o brein_agent brein_agent.exe dynaqplus $(addsuffix .exe,dynaqplus) libcontroller.a libenvironment.a libpolicy.a
.PHONY: all clean
