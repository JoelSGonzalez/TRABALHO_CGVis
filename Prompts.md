# Prompts

## Environment and texturing

- add the texture floor title into the_floor
- load the UV mapping inside the object so the texture stops to seem stretched.

## Player movement and camera

- move all movement logic to a separate archive
- keep the main mostly untouched and clean, leting the movement file handle most of it
- fix main
- hide and lock cursor to the game window so that you can move it freely
- move the camera freely

### Player hitbox shape

- create a bean invisible hitbox for the player moving with the camera, no logic yet
- create the invisible hitbox shape and load it moving with the camera
- make so the camera is at the top of the hitbox not the center
- make so that a keypress "O" for example togles the visibility of the shapes
- the "bean" i meant was like a semisphere at the top, ont on the bottom and a cilinder conecting so it is rotationally simetric and easy to compute
- can also be a single big elipsoid
- the visibility toggle stopped working
- do not worry about top collision, there is no jumping here, the shape becomes unreadable from within. make it an elipsoid ending right bellow the camera
- make the elipsoid static temporarilly so i can properly see it when i move around an
- the shape is a bit to big and might strugle to fit throug, make it slimmer
- now its good move with the camera again

### Collision behavior

- now in the movement make it so it checks colision before moving and if detected puts the player at the limit of movement instead
- the walls arent coliding. also instead of not moving at all, adjust movement to valid spot
- expand the npc sphere into the same elipsoid as the players hitbox, and use it as another hitbox the player colides with

## NPC paths and sphere

### Path creation and visualization

- in a new file, define a cubic bezier curve from the location of "NPC_starting_poit_yard" to "NPC_endpoint" that goes through the door
- add a new curve from the other starting point to the endpoint, the visibility command b should now let me see the resulting curve instead of the player hitbox
- correct the corridor curve to go through the "door" the building entry
- the new path goes through the wall to the door instead of looping around, if necessary chain curves to make cohesive path
- the paths have weird turns simplify to mostly straight-ish lines

### Sphere behavior

- create a moving sphere that can load on either starting point follows the path to the end point waits a few seconds and returns
- make the turns a bit less sharp and increase the movement of the sphere by 50%

### NPC code and route layout

- separate the npc logic from the main file "extract method" style
- make each path consist of at most three joined curves
- corridor path curves in a weird way. do this: segment1 run parallel to the corridor wall and turn 90 degrees to run parallel to front wall until about halfway to the door, segment2 runs parallel to front wall turning in front of the door ending inside the arch, from there to endpoint in a basically straight line. the yard path can be simplified to 2 segments: segment1 walks straight, turns into the door, stops in the arch; segment2 same as corridor segment3
- fine-tune the yard route as a single segment and the corridor route as two joined segments by adjusting their control points before locking in the preferred paths

## Illumination
- the light is leaking toward the cement_floor. Don't use a global illumination method, just fix the cement flox receiving direct lights behind a wall

- switch the illumination points to the gasslight positions
 
- reduce the reflectance of the objects

## Fog

[Pasted Image] I want to recreate the atmospheric fog effect shown in the first reference image in my current 3D scene (second image).

**Main requirement: The fog must start exactly at the beginning of the grass, in the half of the corridor and half of the yard.**

Currently, the scene has a concrete floor in the foreground, followed by a grass-covered area in the background. I want the concrete floor to remain completely clear and visible. As soon as the scene transitions from concrete to grass, the fog should begin appearing and progressively become denser with increasing distance.

**Expected behavior:**

- Keep the foreground concrete floor sharp, fully visible, and unaffected by fog.
- Start the fog at the world-space boundary between the concrete floor and the grass.
- Make the fog transition smooth and gradual, avoiding any visible hard cutoff.
- Increase fog density progressively farther into the grass and background.
- Make distant objects and the horizon gradually disappear into the fog, reproducing the atmospheric depth of the first reference image.
- Use a muted gray color similar to the reference image, maintaining a dark, atmospheric environment.
**Technical requirements:**

- Implement the effect within the existing rendering pipeline.
- Use an appropriate distance-based or world-space fog calculation.
- Do not simply apply a uniform transparent overlay to the entire screen.
- Ensure the fog onset is anchored to the grass boundary rather than arbitrarily to the camera's position.
- Avoid introducing fog over the foreground concrete, even when the camera moves.
- Make parameters such as fog start, fog end, density, and fog color configurable.
**Important constraints:**

- Preserve the existing geometry, textures, materials, lighting, and camera setup.
- Do not modify the grass or concrete textures to simulate fog.
- Do not reproduce the snow particles from the reference image. I only want the atmospheric fog effect.
First, analyze the existing scene and rendering implementation to determine the best way to identify the grass boundary. Then implement the effect with minimal changes to the existing code.


# Features Example
Now, let's implement a new feature:

1. Each object named `snack_...` must have a counter, initially set to **6**.
2. For each counter, an instance must be generated based on the initial position of its corresponding snack.
3. These instances must be positioned with a `y += 1` offset relative to the previous instance, placing each one unit above the preceding instance, up to a maximum of 3 instances.
4. Starting with the fourth instance, its position must be based on the position of **Snack 1**, but with `x += 1`, placing it next to the original object.
5. After this instance, the same pattern must continue, using the previous instance's position as a reference and placing the next instance at `y += 1`.


Now, in addition to this new functionality, we're gonna implement another one:
1. Whenever a NPC is Accepted, A random snack should be deleted on the scene.
Give details of your implementation and ask my approval
1. Each snack space must have a bounding box
2. The user now can interact with the wardrobe
2.1 Whenever the user interacts with the wardrobe, it instantiates a snack from the type that has the least number of snacks. The snack
3 When the user has a snack in hand, it can interact with the bounding boxes of the correspondent snack, and add 1 in the snack counter of the respective snack.
### General stuff

 - resolve warnings
 - compartimentalize the methods in main.cpp to different files each with its own function/purpose/responsability well define
 - hide the cubes used to define the paths
