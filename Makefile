##
## EPITECH PROJECT, 2024
## strace
## File description:
## Makefile
##

SRC	=	Src/main.cpp

OBJ = $(SRC:.cpp=.o)

NAME	=	raytracer

CPPFLAGS	=	-g -std=c++20 -I./Includes -I./External -O3

all: $(NAME)

$(NAME):	$(OBJ)
	g++ $(OBJ) -o $(NAME) $(CPPFLAGS)

%.o:	%.cpp
	g++ -c $< -o $@ $(CPPFLAGS)

clean:
	rm -f $(OBJ)

fclean: clean
	rm -f $(NAME)
	rm -rf lib

re: fclean all

.PHONY: all clean fclean re
