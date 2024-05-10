# Raytracer

This repository contains the source code for our raytracer project. The raytracer is implemented in C++ and uses SFML and PPM for graphics.

## Directory Structure

The project is organized into several directories:

- **Includes**: Contains the header files for the project.
- **Src**: Contains the source files for the project.
- **plugins**: Contains the source code for plugins used in the project.

## Main Components

### Camera

The Camera class is responsible for rendering the scene and handling user input for camera movement and rotation. It provides methods for saving the rendered image to a file and for rendering a preview of the scene.

### Hittable Objects

The project includes several classes that represent hittable objects. These classes are used to define the objects in the scene that can be hit by rays. The base class for these objects is Hittable.

### PDFs

The project includes several classes that represent probability density functions (PDFs). These are used for importance sampling, which can improve the efficiency of the raytracer. The base class for these PDFs is Pdf.

## Building the Project

The project can be built using the provided Makefile. To build the project, run the following command in the terminal:

```makefile
make
```

This will compile the source code and produce an executable named raytracer.

## Plugins

The project includes two plugins: LowResFilter and MedianFilter. These plugins can be built using their respective Makefiles in the plugins/code directory.

## Contributing

How to add a hittable
How to add a material
How to add a plugin

## Configuration file

Talk about libconfig++
Explain each detail of a conf file
