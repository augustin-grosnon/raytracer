##
## EPITECH PROJECT, 2024
## strace
## File description:
## Makefile
##

SRC	=	MedianFilter.cpp \
		../../../Src/Color.cpp

OBJ = $(SRC:.cpp=.o)

NAME	=	medianfilter.so

CPPFLAGS	=	-g -std=c++20 -I./../../../Includes -O3 -fPIC -fno-gnu-unique

all: $(NAME)

$(NAME):	$(OBJ)
	g++ -shared $(OBJ) -o $(NAME) $(CPPFLAGS) -lconfig++
	mkdir -p ../../bin
	mv ./$(NAME) ../../bin/$(NAME)

%.o:	%.cpp
	g++ -c $< -o $@ $(CPPFLAGS)

clean:
	rm -f $(OBJ)

fclean: clean
	rm -f $(NAME)
	rm -f ../../bin/$(NAME)

re: fclean all

.PHONY: all clean fclean re
