##
## EPITECH PROJECT, 2024
## B-NWP-400-STG-4-1-myteams-noe.tritsch
## File description:
## Makefile
##


SRC		=	src/Main.cpp \
			src/Image.cpp \
			src/Vector3D.cpp \
			src/Point3D.cpp \
			src/Color.cpp \
			src/Ray.cpp

OBJ		=	$(SRC:.cpp=.o)

NAME	=   raytracer

CPPFLAGS	=	-Wall -Wextra

all: $(NAME)

$(NAME): $(OBJ)
	g++ $(OBJ) -o $(NAME) $(CFLAGS)

clean:
	rm -f $(OBJ)

fclean: clean
	rm -f $(NAME)

re: fclean all

.PHONY: all clean fclean re
