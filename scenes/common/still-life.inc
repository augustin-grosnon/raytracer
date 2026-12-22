// A few objects of each material, to see what the image and camera settings change.

include = ["common/studio.inc"];

objects = (
    {
        type = "mesh";
        path = "assets/meshes/teapot.obj";
        smooth = true;
        material = { type = "plastic"; roughness = 0.1; color = [0.05, 0.2, 0.55]; };
        transforms = ({ scale = 0.62; }, { translate = [-0.3, 0.0, -0.8]; });
    },
    {
        type = "sphere";
        center = [2.9, 1.0, 0.3];
        radius = 1.0;
        material = { type = "glass"; };
    },
    {
        type = "sphere";
        center = [-3.5, 0.9, 0.2];
        radius = 0.9;
        material = { type = "metal"; color = [0.95, 0.75, 0.4]; roughness = 0.1; };
    },
    {
        type = "torus";
        center = [1.0, 0.25, 2.0];
        radius = 0.7;
        tubeRadius = 0.25;
        material = "red";
        transforms = ({ rotate = 90.0; axis = "x"; });
    },
    {
        type = "cylinder";
        center = [5.0, 0.0, -1.0];
        radius = 0.7;
        height = 2.4;
        material = { type = "diffuse"; color = { type = "marble"; frequency = 3.0; }; };
    },
    {
        type = "box";
        from = [-6.0, 0.0, -1.8];
        to = [-4.6, 1.4, -0.4];
        material = "yellow";
        transforms = ({ rotate = 25.0; axis = "y"; });
    }
);
