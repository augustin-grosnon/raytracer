// Floor, wall, lamp and camera that most scenes share.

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

environment = {
    image = "assets/environments/studio.hdr";
    color = [0.45, 0.45, 0.45];
};

materials = {
    backdrop = { type = "diffuse"; color = [0.55, 0.56, 0.58]; };
    lamp = { type = "light"; intensity = 9.0; };
    white = { type = "diffuse"; color = [0.8, 0.8, 0.8]; };
    red = { type = "diffuse"; color = [0.75, 0.12, 0.08]; };
    green = { type = "diffuse"; color = [0.12, 0.5, 0.16]; };
    blue = { type = "diffuse"; color = [0.1, 0.25, 0.7]; };
    yellow = { type = "diffuse"; color = [0.85, 0.55, 0.08]; };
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
    },
    {
        type = "quad";
        corner = [-7.0, 9.0, 1.0];
        u = [5.0, 0.0, 0.0];
        v = [0.0, 1.5, 4.0];
        material = "lamp";
    }
);
