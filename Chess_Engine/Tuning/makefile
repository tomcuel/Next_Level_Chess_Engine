# Build of the tools that adjust the weights of the evaluation : the generator of positions and the tuner
# the objects are put in build/, with the same options as the engine
CC=gcc
CGFLAGS=-O2 -flto -Wall -Wfatal-errors

ENGINE_SRC = $(wildcard ../Alpha_Beta/*.c) $(wildcard ../Game_Treatment/*.c) ../Useful/Utility.c
ENGINE_OBJ = $(patsubst ../%.c,build/%.o,$(ENGINE_SRC))

# Generate_Positions.x : makes the engine play against itself and writes the quiet positions of the games
# Tuner.x : finds the weights that predict best the results of these games
all : Generate_Positions.x Tuner.x

%.x : build/Tuning/%.o $(ENGINE_OBJ)
	$(CC) $(CGFLAGS) -o $@ $^ -lm -lpthread

# to keep the objects between two builds
.PRECIOUS : build/Tuning/%.o build/%.o

build/Tuning/%.o : %.c
	@mkdir -p $(dir $@)
	$(CC) $(CGFLAGS) -MMD -MP -o $@ -c $<

build/%.o : ../%.c
	@mkdir -p $(dir $@)
	$(CC) $(CGFLAGS) -MMD -MP -o $@ -c $<

# the headers each object depends on (written by the compiler with -MMD), so changing a .h recompiles what includes it
-include $(wildcard build/*/*.d)

clean:
	rm -rf build

realclean: clean
	rm -f *.x
