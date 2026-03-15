/*******************************************************************
** This code is part of Breakout.
**
** Breakout is free software: you can redistribute it and/or modify
** it under the terms of the CC BY 4.0 license as published by
** Creative Commons, either version 4 of the License, or (at your
** option) any later version.
******************************************************************/


#include "game.h"
#include "GameLevel.h"
#include "ResourceManager.h"
#include "sprite_renderer.h"
#include "GameObject.h"
#include "ballobject.h"

#include <algorithm>





// Game-related State data - Inys Maness added Spaceship Object to 
// have an endgoal object for the player to reach.
SpriteRenderer* Renderer;
GameObject* Player;
BallObject* Ball;
GameObject* SpaceshipObject;



// Inys Maness added this namespace to contain some collision 
// information, specifically to work on the behavior of losing pikmin 
// according to certain color-coded tiles.

namespace
{


    // Simple AABB overlap check for player-vs-tile collision.
    bool IsAabbOverlap(const GameObject& one, const GameObject& two)
    {
        // Use strict overlap checks so edge touching is not treated as penetration.
        bool collisionX = one.Position.x < two.Position.x + two.Size.x &&
            one.Position.x + one.Size.x > two.Position.x;
        bool collisionY = one.Position.y < two.Position.y + two.Size.y &&
            one.Position.y + one.Size.y > two.Position.y;
        return collisionX && collisionY;
    }

    // Returns true for level bricks that should consume one Pikmin on destroy:
    // yellow (tile code 3) and blue (tile code 4).
    bool IsPikminConsumingBrick(const GameObject& brick)
    {
        if (brick.IsSolid)
            return false;

        const bool isYellow = brick.Color.r == 1.0f && brick.Color.g == 1.0f && brick.Color.b == 0.0f;
        const bool isBlue = brick.Color.r == 0.0f && brick.Color.g == 0.0f && brick.Color.b == 1.0f;
        return isYellow || isBlue;
    }

    // Resolve collisions against solid tiles on a single axis.
    // This keeps movement stable and prevents passing through stone blocks.
    void ResolveSolidTileCollisions(GameObject& player, std::vector<GameObject>& bricks, float movement, bool horizontalAxis)
    {
        if (movement == 0.0f)
            return;

        // Resolve once per axis using the nearest blocking boundary to avoid snap/teleport artifacts.
        float resolvedPosition = horizontalAxis ? player.Position.x : player.Position.y;

        for (GameObject& brick : bricks)
        {
            if (!brick.IsSolid || brick.Destroyed)
                continue;

            if (!IsAabbOverlap(player, brick))
                continue;

            if (horizontalAxis)
            {
                if (movement > 0.0f)
                    resolvedPosition = std::min(resolvedPosition, brick.Position.x - player.Size.x);
                else
                    resolvedPosition = std::max(resolvedPosition, brick.Position.x + brick.Size.x);
            }
            else
            {
                if (movement > 0.0f)
                    resolvedPosition = std::min(resolvedPosition, brick.Position.y - player.Size.y);
                else
                    resolvedPosition = std::max(resolvedPosition, brick.Position.y + brick.Size.y);
            }
        }

        if (horizontalAxis)
            player.Position.x = resolvedPosition;
        else
            player.Position.y = resolvedPosition;
    }
}


// This function within the Game.h file, elaborated here, is 
// from the original Breakout game from OpenGL- it sets the game state 
// to active, and begins the process of setting up the game window. (Constructor)

Game::Game(unsigned int width, unsigned int height)
    : State(GAME_ACTIVE), Keys()
{
    this->Width = width, this->Height = height;
}

//This is the deconstructor (~Game) for the Game Constructor function. 
// This will release the resources held and used to construct the game assets. 
// It is part of the original Breakout code, with an added 
// Spaceship Object to account for the endgoal we constructed.


Game::~Game()
{
    delete Renderer;
    delete Player;
  
    delete SpaceshipObject;
    
}

//This is the initialization function, which loads 
// our shaders, textures, levels, and various game environment data. 

void Game::Init()
{
    // load shaders
    ResourceManager::LoadShader("shader.vs", "shader.frag", nullptr, "sprite");
    // configure shaders
    glm::mat4 projection = glm::ortho(0.0f, static_cast<float>(Width),
        static_cast<float>(Height), 0.0f, -1.0f, 1.0f);
    ResourceManager::GetShader("sprite").Use().SetInteger("image", 0);
    ResourceManager::GetShader("sprite").SetMatrix4("projection", projection);
    // set render-specific controls
    Renderer = new SpriteRenderer(ResourceManager::GetShader("sprite"));

    // load textures - including textures from the original tutorial 
    // and some made by Bastión Toledo-Altamirano for the PikminDemake project (Lines 150-151, 154-158).
    // Also; Optional background texture loading (currently disabled).
    // ResourceManager::LoadTexture("../textures/background.jpg", false, "background");
    ResourceManager::LoadTexture("../textures/Red_Pikmin_Leaf.png", true, "face");
    ResourceManager::LoadTexture("../textures/Spaceship.png", true, "ship");
    ResourceManager::LoadTexture("../textures/block.png", false, "block");
    ResourceManager::LoadTexture("../textures/block_solid.png", false, "block_solid");
    ResourceManager::LoadTexture("../textures/astrogoob.png", true, "astrogoob");
    ResourceManager::LoadTexture("../textures/GameOver.png", true, "GameOver");
    ResourceManager::LoadTexture("../textures/Restart.png", true, "Restart");
    ResourceManager::LoadTexture("../textures/Quit.png", true, "Quit");
    ResourceManager::LoadTexture("../textures/Win.png", true, "Win");

    // load levels - designed by Inys Maness using the existing brick 
    // system, now including a space at the top for the spaceship, 
    // and colored bricks for game obstacles.
    LoadLevels();
    this->Level = 0;

    // configure game objects - The player, now an astronaut representing olimar from the modern Pikmin games; 
    // The spaceship, representing the Dolphin from the first pikmin game; 
    // and the ball from the original Breakout tutorial. 

    glm::vec2 playerPos = glm::vec2(this->Width / 2.0f - PLAYER_SIZE.x / 2.0f, this->Height - PLAYER_SIZE.y);
    Player = new GameObject(playerPos, PLAYER_SIZE, ResourceManager::GetTexture("astrogoob"));
    glm::vec2 shipPos = glm::vec2(this->Width * 0.5f - SHIP_SIZE.x * 0.5f, 10.0f);
    SpaceshipObject = new GameObject(shipPos, SHIP_SIZE, ResourceManager::GetTexture("ship"));
    glm::vec2 ballPos = playerPos + glm::vec2(PLAYER_SIZE.x / 2.0f - BALL_RADIUS, -BALL_RADIUS * 2.0f);
    Ball = new BallObject(ballPos, BALL_RADIUS, INITIAL_BALL_VELOCITY, ResourceManager::GetTexture("face"));

    //Creating the Pikmin instances, by rendering sprites that 
    // are colamped to the player. Added by Inys Maness.

    ResetIcons();
}

//The game update function, which checks for various things 
// in the game environment that need to change in the next frame. 
// Originally in the Breakout Tutorial, but modified 
// to fit this new take on the template. 

void Game::Update(float dt)
{
    if (this->State != GAME_ACTIVE)
        return;

    // update objects
    Ball->Move(dt, this->Width);
    // check for collisions
    this->DoCollisions();

    //Enter Win state as soon as level advancement is greater than 4.

    if (this->Level > 3)
    {
        this->State = GAME_WIN;
        return;
    }

    // Enter lose state as soon as all Pikmin are consumed. - Added by Inys Maness
    if (this->IconObjects.empty())
    {
        this->State = GAME_LOSE;
        return;
    }

   
    if (Player != nullptr && !this->IconObjects.empty())
    {
        float gapx = 10.0f;
        float gapy = 10.0f;
        float TotalWidth = static_cast <float> (this->IconObjects.size()) * this->IconObjects[0].Size.x + static_cast <float> (this->IconObjects.size() - 1) * gapx;
        float Startx = Player->Position.x + (Player->Size.x - TotalWidth) * 0.5f;
        float y = Player->Position.y + gapy + this->IconObjects[0].Size.y;
        for (int i = 0; i < this->IconObjects.size(); i++)
        {
            GameObject& icon = this->IconObjects[i];
            float x = Startx + static_cast <float>(i) * (icon.Size.x + gapx);
            x = glm::clamp(x, 0.0f, static_cast <float>(this->Width) - icon.Size.x);
            y = glm::clamp(y, 0.0f, static_cast <float>(this->Height) - icon.Size.y);
            icon.Position = glm::vec2(x, y);


        }
    }
}

// The game processinput function, where player movement and some boundaries.


void Game::ProcessInput(float dt)
{
    if (this->State == GAME_ACTIVE)
    {
        float velocity = PLAYER_VELOCITY * dt;
        float moveX = 0.0f;
        float moveY = 0.0f;

        // Save position before movement so the stuck ball can follow exactly.
        glm::vec2 previousPlayerPosition = Player->Position;

        // Build movement vector from input. Modified by 
        // Inys Maness to be simpler and remove BallStuck 
        // logic from the original tutorial. 

        if (this->Keys[GLFW_KEY_A])
        {
            moveX -= velocity;
        }
        if (this->Keys[GLFW_KEY_S])
        {
            moveY += velocity;
        }

        if (this->Keys[GLFW_KEY_D])
        {
            moveX += velocity;
        }
        if (this->Keys[GLFW_KEY_W])
        {
            moveY -= velocity;
        }

        // Move on X, resolve collisions against stone blocks, then clamp to screen. - Added by I. Maness
        Player->Position.x += moveX;
        ResolveSolidTileCollisions(*Player, this->Levels[this->Level].Bricks, moveX, true);

        // Move on Y, resolve collisions against stone blocks, then clamp to screen. - Added by I. Maness
        Player->Position.y += moveY;
        ResolveSolidTileCollisions(*Player, this->Levels[this->Level].Bricks, moveY, false);

        // Treat screen edges as solid collision bounds for the player. - Added by I. Maness
        const float minX = 0.0f;
        const float minY = 0.0f;
        const float maxX = static_cast<float>(this->Width) - Player->Size.x;
        const float maxY = static_cast<float>(this->Height) - Player->Size.y;
        Player->Position.x = glm::clamp(Player->Position.x, minX, maxX);
        Player->Position.y = glm::clamp(Player->Position.y, minY, maxY);

        if (Ball->Stuck)
        {
            glm::vec2 playerDelta = Player->Position - previousPlayerPosition;
            Ball->Position += playerDelta;
        }

    }
}

//The game render function from the original tutorial, modified by I. Maness

void Game::Render()
{
    if (this->State == GAME_ACTIVE)
    {
        // draw level
        this->Levels[this->Level].Draw(*Renderer);
        // draw player
        Player->Draw(*Renderer);

        // Draw the pikmin - Added by I. Maness
        for (GameObject& object : this->IconObjects)
        {
            object.Draw(*Renderer);
        }

        // draw Spaceship -  - Added by I. Maness
        if (SpaceshipObject != nullptr)
            SpaceshipObject->Draw(*Renderer);

    }

    //Game Lose behavior; if the player lsoes it generates a screen that can allow the player to quit or restart.  - Added by I. Maness

    if (this->State == GAME_LOSE)
    {
        ResetPlayer();
        Player->Draw(*Renderer);
        Renderer->DrawSprite(ResourceManager::GetTexture("GameOver"), glm::vec2(550.0f, 50.0f), glm::vec2(500.0f, 200.0f), 0.0f);
        Renderer->DrawSprite(ResourceManager::GetTexture("Restart"), glm::vec2(550.0f, 200.0f), glm::vec2(300.0f, 200.0f), 0.0f);
        Renderer->DrawSprite(ResourceManager::GetTexture("Quit"), glm::vec2(550.0f, 500.0f), glm::vec2(300.0f, 200.0f), 0.0f);
        if (this->Keys[GLFW_KEY_E])
        {
            const unsigned int currentLevel = this->Level;
            this->State = GAME_ACTIVE;
            LoadLevels();
            this->Level = currentLevel;
            ResetPlayer();
            ResetIcons();
            return;
        }
        if (this->Keys[GLFW_KEY_Q])
        {
            // delete all resources as loaded using the resource manager
            // ---------------------------------------------------------
            ResourceManager::Clear();

            glfwTerminate();
            return;
        }

    }

    // Game Win Behavior - Similar behavior to losing, but now the 
    // message is different and the astronaut has reached his spaceship. -  Added by I. Maness

    else if (this->State == GAME_WIN)
    {
        ResetPlayer();
        Player->Draw(*Renderer);
        Renderer->DrawSprite(ResourceManager::GetTexture("Win"), glm::vec2(550.0f, 50.0f), glm::vec2(500.0f, 350.0f), 0.0f);
        Renderer->DrawSprite(ResourceManager::GetTexture("ship"), glm::vec2(550.0f, 400.0f), glm::vec2(250.0f, 350.0f), 0.0f);
        Renderer->DrawSprite(ResourceManager::GetTexture("Restart"), glm::vec2(900.0f, 300.0f), glm::vec2(300.0f, 200.0f), 0.0f);
        Renderer->DrawSprite(ResourceManager::GetTexture("Quit"), glm::vec2(900.0f, 500.0f), glm::vec2(300.0f, 200.0f), 0.0f);
        if (this->Keys[GLFW_KEY_E])
        {
            this->State = GAME_ACTIVE;
            this->Level = 0;
            LoadLevels();
            ResetPlayer();
            ResetIcons();
            return;
        }
        if (this->Keys[GLFW_KEY_Q])
        {
            // delete all resources as loaded using the resource manager
            // ---------------------------------------------------------
            ResourceManager::Clear();

            glfwTerminate();
            return;
        }
    }
}


// The game reset function, loading each level again when needed. From the original tutorial. 

void Game::ResetLevel()
{
    if (this->Level == 0)
        this->Levels[0].Load("../levels/one.lvl", this->Width, this->Height / 2);
    else if (this->Level == 1)
        this->Levels[1].Load("../levels/two.lvl", this->Width, this->Height / 2);
    else if (this->Level == 2)
        this->Levels[2].Load("../levels/three.lvl", this->Width, this->Height / 2);
    else if (this->Level == 3)
        this->Levels[3].Load("../levels/four.lvl", this->Width, this->Height / 2);
}

void Game::LoadLevels()
{
    this->Levels.clear();
    this->Levels.reserve(4);

    GameLevel one; one.Load("../levels/one.lvl", this->Width, this->Height / 2);
    GameLevel two; two.Load("../levels/two.lvl", this->Width, this->Height / 2);
    GameLevel three; three.Load("../levels/three.lvl", this->Width, this->Height / 2);
    GameLevel four; four.Load("../levels/four.lvl", this->Width, this->Height / 2);

    this->Levels.push_back(one);
    this->Levels.push_back(two);
    this->Levels.push_back(three);
    this->Levels.push_back(four);
}


// The player reset function, loading each level again when needed. From the original tutorial. 

void Game::ResetPlayer()
{
    // reset player/ball stats
    Player->Size = PLAYER_SIZE;
    Player->Position = glm::vec2(this->Width / 2.0f - PLAYER_SIZE.x / 2.0f, this->Height - PLAYER_SIZE.y);
    Ball->Reset(Player->Position + glm::vec2(PLAYER_SIZE.x / 2.0f - BALL_RADIUS, -(BALL_RADIUS * 2.0f)), INITIAL_BALL_VELOCITY);
}

void Game::ResetIcons()
{
    this->IconObjects.clear();

    Texture2D iconTexture = ResourceManager::GetTexture("face");
    glm::vec2 iconSize(48.0f, 48.0f);
    constexpr int kIconCount = 3;

    this->IconObjects.reserve(kIconCount);
    for (int i = 0; i < kIconCount; ++i)
    {
        this->IconObjects.emplace_back(glm::vec2(0.0f, 0.0f), iconSize, iconTexture);
    }
}

// The collision detection system. modified from the original 
// to include Pikmin death mechanics and new player goal. 

bool CheckCollision(GameObject& one, GameObject& two);
Collision CheckCollision(BallObject& one, GameObject& two);
Direction VectorDirection(glm::vec2 closest);

void Game::DoCollisions()
{
    for (GameObject& box : this->Levels[this->Level].Bricks)
    {
        if (!box.Destroyed)
        {
            Collision collision = CheckCollision(*Ball, box);
            if (std::get<0>(collision)) // if collision is true
            {
                // destroy block if not solid
                if (!box.IsSolid)
                {
                    box.Destroyed = true;
                    // Yellow/blue bricks reduce the Pikmin count near the player.
                    if (IsPikminConsumingBrick(box) && !this->IconObjects.empty())
                    {
                        this->IconObjects.pop_back();
                    }
                }
         
                
            }
        }
    }


    // Touching the spaceship advances to the next level
    // only when the current level is already cleared. - Added by I. Maness
    if (SpaceshipObject != nullptr && Player != nullptr && CheckCollision(*SpaceshipObject, *Player))
    {
        if (this->State == GAME_ACTIVE && this->Levels[this->Level].IsCompleted())
        {
            ++this->Level;
            if (this->Level >= this->Levels.size())
            {
                this->State = GAME_WIN;
            }
            else
            {
                this->ResetLevel();
                this->ResetPlayer();
            }
        }
    }
}

//This section is from the original Breakout tutorial and handled collision types and information. 

bool CheckCollision(GameObject& one, GameObject& two) // AABB - AABB collision
{
    // collision x-axis?
    bool collisionX = one.Position.x + one.Size.x >= two.Position.x &&
        two.Position.x + two.Size.x >= one.Position.x;
    // collision y-axis?
    bool collisionY = one.Position.y + one.Size.y >= two.Position.y &&
        two.Position.y + two.Size.y >= one.Position.y;
    // collision only if on both axes
    return collisionX && collisionY;
}

Collision CheckCollision(BallObject& one, GameObject& two) // AABB - Circle collision
{
    // get center point circle first 
    glm::vec2 center(one.Position + one.Radius);
    // calculate AABB info (center, half-extents)
    glm::vec2 aabb_half_extents(two.Size.x / 2.0f, two.Size.y / 2.0f);
    glm::vec2 aabb_center(two.Position.x + aabb_half_extents.x, two.Position.y + aabb_half_extents.y);
    // get difference vector between both centers
    glm::vec2 difference = center - aabb_center;
    glm::vec2 clamped = glm::clamp(difference, -aabb_half_extents, aabb_half_extents);
    // Add clamped offset to AABB center to get the closest point to the circle.
    glm::vec2 closest = aabb_center + clamped;
    // now retrieve vector between center circle and closest point AABB and check if length < radius
    difference = closest - center;

    if (glm::length(difference) < one.Radius) // not <= since in that case a collision also occurs when object one exactly touches object two, which they are at the end of each collision resolution stage.
        return std::make_tuple(true, VectorDirection(difference), difference);
    else
        return std::make_tuple(false, UP, glm::vec2(0.0f, 0.0f));
}

// calculates which direction a vector is facing (N,E,S or W)
Direction VectorDirection(glm::vec2 target)
{
    glm::vec2 compass[] = {
        glm::vec2(0.0f, 1.0f),	// up
        glm::vec2(1.0f, 0.0f),	// right
        glm::vec2(0.0f, -1.0f),	// down
        glm::vec2(-1.0f, 0.0f)	// left
    };
    float max = 0.0f;
    unsigned int best_match = -1;
    for (unsigned int i = 0; i < 4; i++)
    {
        float dot_product = glm::dot(glm::normalize(target), compass[i]);
        if (dot_product > max)
        {
            max = dot_product;
            best_match = i;
        }
    }
    return (Direction)best_match;
}
