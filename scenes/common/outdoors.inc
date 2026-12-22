// A few objects under the open sky.

image = {
    width = 960;
    height = 540;
    samples = 256;
    denoise = true;
    exposure = 0.45;
};

camera = {
    position = [0.0, 1.8, 11.0];
    target = [0.0, 1.7, 0.0];
    fieldOfView = 36.0;
};

objects = (
    {
        type = "cylinder";
        center = [0.0, -0.4, 0.0];
        radius = 6.5;
        height = 0.4;
        material = { type = "diffuse"; color = [0.6, 0.6, 0.6]; };
    },
    {
        type = "sphere";
        center = [-3.0, 1.4, 0.0];
        radius = 1.4;
        material = { type = "metal"; color = [0.95, 0.95, 0.95]; };
    },
    {
        type = "sphere";
        center = [0.0, 1.4, 0.0];
        radius = 1.4;
        material = { type = "plastic"; roughness = 0.1; color = [0.7, 0.08, 0.05]; };
    },
    {
        type = "sphere";
        center = [3.0, 1.4, 0.0];
        radius = 1.4;
        material = { type = "glass"; };
    }
);
