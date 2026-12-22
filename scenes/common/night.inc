// The studio without its lamp and sky, for scenes that bring their own lights.

image = {
    width = 960;
    height = 540;
    samples = 256;
    denoise = true;
};

camera = {
    position = [0.0, 3.0, 13.0];
    target = [0.0, 1.3, 0.0];
    fieldOfView = 30.0;
};

environment = { color = [0.015, 0.017, 0.022]; };

materials = {
    backdrop = { type = "diffuse"; color = [0.55, 0.56, 0.58]; };
    white = { type = "diffuse"; color = [0.8, 0.8, 0.8]; };
};

objects = (
    {
        type = "quad";
        corner = [-30.0, 0.0, 30.0];
        u = [60.0, 0.0, 0.0];
        v = [0.0, 0.0, -36.0];
        material = "backdrop";
    },
    {
        type = "quad";
        corner = [-30.0, 0.0, -6.0];
        u = [60.0, 0.0, 0.0];
        v = [0.0, 30.0, 0.0];
        material = "backdrop";
    }
);
