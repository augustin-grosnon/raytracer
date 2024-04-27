/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** Scene.hpp
*/

#ifndef B_OOP_400_STG_4_1_RAYTRACER_FLORENT_GUITTRE_SCENE_HPP
    #define B_OOP_400_STG_4_1_RAYTRACER_FLORENT_GUITTRE_SCENE_HPP
    #include <libconfig.h++>
    #include <iostream>
    #include <array>
    #include <memory>

class Scene {
public:
    Scene();
    ~Scene();

    void parse();

    Camera &getCamera() { return camera; }
    HittableList &getWorld() { return world; }

private:
    std::array<std::string, 9> types;
    libconfig::Config cfg;
    Camera camera;
    HittableList world;

    std::shared_ptr<Dielectric> glass;

    void parseRecursive(const libconfig::Setting &root);
    void parseElementType(const libconfig::Setting &element);
    void parseElementPerName(const libconfig::Setting &element);

    void registerCamera(const libconfig::Setting &camera);
    void registerPrimitives(const libconfig::Setting &primitives);
    void registerSphere(const libconfig::Setting &sphere);
};

#endif //B_OOP_400_STG_4_1_RAYTRACER_FLORENT_GUITTRE_SCENE_HPP
