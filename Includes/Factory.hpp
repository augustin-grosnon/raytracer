/*
** EPITECH PROJECT, 2024
** B-OOP-400-STG-4-1-raytracer-florent.guittre
** File description:
** Raytracer.hpp
*/

#ifndef B_OOP_400_STG_4_1_RAYTRACER_FLORENT_GUITTRE_RAYTRACER_HPP
    #define B_OOP_400_STG_4_1_RAYTRACER_FLORENT_GUITTRE_RAYTRACER_HPP
    #include <memory>

namespace raytracer
{
    template<typename MaterialType, typename... Args>
    std::shared_ptr<MaterialType> createMaterial(Args&&... args)
    {
        return std::make_shared<MaterialType>(std::forward<Args>(args)...);
    }

    template<typename HittableType, typename... Args>
    std::shared_ptr<HittableType> createHittable(Args&&... args)
    {
        return std::make_shared<HittableType>(std::forward<Args>(args)...);
    }
    template<typename TransformationType, typename... Args>
    std::shared_ptr<TransformationType> applyTransformation(Args&&... args)
    {
        return std::make_shared<TransformationType>(std::forward<Args>(args)...);
    }
};

#endif //B_OOP_400_STG_4_1_RAYTRACER_FLORENT_GUITTRE_RAYTRACER_HPP
