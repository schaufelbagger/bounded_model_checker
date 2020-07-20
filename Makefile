#
# Makefile for CAV Project
#
# Targets:
#   all     builds test program
#   test    runs a predefined set of tests
#	clean	deletes build files
# 

FILENAME    = bmc

SRC_DIR		= ./src
OBJ_DIR		= ./obj

SRCS		= $(wildcard $(SRC_DIR)/*.cpp)

OBJECTS     = $(SRCS:$(SRC_DIR)%.cpp=$(OBJ_DIR)%.o)
LIBOBJECTS  =

INCLUDES	= $(dir $(SRCS)) $(INC_DIR)
LIBS 		= 

DEFINES		= 

CCLD        = g++
CCFLAGS     = -Wall -std=c++17
CCFLAGS    += $(DEFINES:%=-D%) $(INCLUDES:%=-I%) 
LDFLAGS     = -std=c++17

all: $(OBJ_DIR) $(FILENAME)

$(FILENAME): $(OBJECTS)
	$(CCLD) $(LDFLAGS) -o $@ $(OBJECTS) $(LIBS:%=-f%)

$(OBJ_DIR)/%.o : $(SRC_DIR)/%.cpp
	$(CCLD) $(CCFLAGS) -c -o $@ $< $(LIBS:%=-f%)

$(OBJ_DIR):
	mkdir -p $(dir $(OBJECTS))

test: 
	bash tests/test.sh

clean:
	rm -f $(FILENAME)
	rm -rf $(OBJ_DIR)
