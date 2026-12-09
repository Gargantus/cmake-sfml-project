#include <algorithm>
#include <cfloat>
#include <cmath>
#include <fstream>
#include <iostream>
#include <optional>
#include <SFML/Graphics.hpp>
#include <vector>

float lerp(float a, float b, float t) {
	return a + t * (b - a);
}

sf::Texture groundTexture;
sf::Texture questionTexture;
sf::Texture brickTexture;
sf::Texture skyTexture;
sf::Texture luigiTexture;
sf::Texture marioTexture;
sf::Texture starTexture;
sf::Texture arrowTexture;

float maxSpeed = 500.f;
float accelRate = 12.f;
float deceleration = 10.f;
float deltaTime = 0.f;

std::vector<sf::Sprite> tiles;

float cameraY = 540.f;
float pushWindow = 25.f;
float defaultCameraPos = 500.f;
float lastCameraPos = defaultCameraPos;

// Render window
unsigned screenWidth = 1920;
unsigned screenHeight = 1080;

// Camera mode
bool useMainCamera = true;
bool autoSplitScreen = true;

int tileSize = 96;

sf::Sprite starSprite(starTexture);
bool hasStar = false;
const std::vector<std::string> levelPaths = {
	"src/levels/level1.txt",
	"src/levels/level2.txt",
	"src/levels/level3.txt"
};
size_t currentLevelIndex = 0;

int marioWins = 0;
int luigiWins = 0;

float goalWaitDuration = 3.f;
float goalTimer = 0.f;
bool goalReached = false;
float splitBuffer = 400.f;

class Player {
public:
	sf::Sprite sprite;
	sf::Sprite arrowSprite;
	sf::Vector2f input{0.f, 0.f};
	sf::Vector2f velocity{0.f, 0.f};

	sf::Keyboard::Key leftButton;
	sf::Keyboard::Key rightButton;
	sf::Keyboard::Key upButton;
	sf::Keyboard::Key downButton;
	sf::View view;
	float cameraPos = defaultCameraPos;
	float cameraSpeed = 0.f;
	bool rectCollision;

	Player(sf::Keyboard::Key leftKey, sf::Keyboard::Key rightKey,
		   sf::Keyboard::Key upKey, sf::Keyboard::Key downKey,
		   sf::Texture* texture, sf::Vector2f startPos, sf::FloatRect viewport, sf::Texture* arrowTexture, bool rectCollision)
		: sprite(*texture),
		  leftButton(leftKey),
		  rightButton(rightKey),
		  upButton(upKey),
		  downButton(downKey), arrowSprite(*arrowTexture), rectCollision(rectCollision)
	{
		sprite.setPosition(startPos);
		sf::Vector2f viewSize(viewport.size.x * static_cast<float>(screenWidth),
							  viewport.size.y * static_cast<float>(screenHeight));
		view = sf::View(sf::Vector2f(defaultCameraPos, screenHeight / 2.f), viewSize);
		view.setViewport(viewport);
		sf::FloatRect bounds = sprite.getLocalBounds();
		sprite.setOrigin({bounds.size.x * 0.5f, bounds.size.y * 0.5f});
	}
};

void handleMovement(Player& player);
bool generateTiles(const std::string& path);
bool loadTextures();
void handleCamera(Player& player);
void updateCameraMode(Player& mario, Player& luigi, sf::View& mainView);
void drawWorld(sf::RenderWindow& window, const Player& mario, const Player& luigi);
bool collideSprite(sf::Sprite& mover, const sf::Sprite& obstacle);
sf::Vector2f resolveCircleRectSeparation(sf::Vector2f c, float rho, const sf::Sprite& rectSprite);
bool checkStarCollision(Player& player);
void restartLevel(Player& mario, Player& luigi, sf::View& mainView);

int main()
{
	if (!loadTextures()) {
		std::cerr << "Failed to load one or more textures.\n";
		return -1;
	}

	if (!generateTiles("src/levels/level2.txt")) {
		std::cerr << "Failed to open level file.\n";
		return -1;
	}

	sf::RenderWindow window(sf::VideoMode({ screenWidth, screenHeight }), "Mario");
	sf::Clock clock;

	Player mario(sf::Keyboard::Key::A, sf::Keyboard::Key::D,
				 sf::Keyboard::Key::W, sf::Keyboard::Key::S,
				 &marioTexture, sf::Vector2f(300.f, 300.f),
				 sf::FloatRect({0.f, 0.f}, {0.5f, 1.f}), &arrowTexture, true);

	Player luigi(sf::Keyboard::Key::Left, sf::Keyboard::Key::Right,
				 sf::Keyboard::Key::Up, sf::Keyboard::Key::Down,
				 &luigiTexture, sf::Vector2f(400.f, 300.f),
				 sf::FloatRect({0.5f, 0.f}, {0.5f, 1.f}), &arrowTexture, false);

	sf::View mainView(sf::Vector2f(defaultCameraPos, screenHeight / 2.f),
					   sf::Vector2f(static_cast<float>(screenWidth), static_cast<float>(screenHeight)));
	mainView.setViewport(sf::FloatRect({0.f, 0.f}, {1.f, 1.f}));

	while (window.isOpen())
	{
		deltaTime = clock.restart().asSeconds();

		while (const std::optional event = window.pollEvent())
		{
			if (event->is<sf::Event::Closed>()) {
				window.close();
			}

			if (const auto* key = event->getIf<sf::Event::KeyPressed>()) {
				if (key->code == sf::Keyboard::Key::Tab) {
					autoSplitScreen = false;
					useMainCamera = !useMainCamera;
				} else if (key->code == sf::Keyboard::Key::Space) {
					autoSplitScreen = true;
				}
			}
		}

		if (!goalReached) {
			handleMovement(mario);
			handleMovement(luigi);

			if (checkStarCollision(mario)) {
				marioWins++;
				goalReached = true;
				goalTimer = 0.f;
				std::cout << "[DEBUG] Mario won! Wins -> Mario: " << marioWins
						  << ", Luigi: " << luigiWins << "\n";
			} else if (checkStarCollision(luigi)) {
				luigiWins++;
				goalReached = true;
				goalTimer = 0.f;
				std::cout << "[DEBUG] Luigi won! Wins -> Mario: " << marioWins
						  << ", Luigi: " << luigiWins << "\n";
			}
		} else {
			goalTimer += deltaTime;
			if (goalTimer >= goalWaitDuration) {
				restartLevel(mario, luigi, mainView);
			}
		}

		handleCamera(mario);
		handleCamera(luigi);
		updateCameraMode(mario, luigi, mainView);

		window.clear(sf::Color::Black);

		if (useMainCamera) {
			window.setView(mainView);
			drawWorld(window, mario, luigi);
		}
		else {
			for (Player* p : { &mario, &luigi }) {
				window.setView(p->view);
				drawWorld(window, mario, luigi);
			}
		}

		window.display();
	}

	return 0;
}

bool checkStarCollision(Player& player) {
	if (!hasStar) {
		return false;
	}

	bool hit = false;
	if (player.rectCollision) {
		hit = collideSprite(player.sprite, starSprite);
	} else {
		sf::Vector2f sep = resolveCircleRectSeparation(player.sprite.getPosition(), 20.f, starSprite);
		hit = (sep.x != 0.f || sep.y != 0.f);
	}

	if (hit) {
		hasStar = false;
		return true;
	}

	return false;
}

sf::Vector2f resolveCircleRectSeparation(
	sf::Vector2f c,
	float rho,
	const sf::Sprite& rectSprite
) {
	sf::FloatRect bounds = rectSprite.getLocalBounds();
	sf::Vector2f scale = rectSprite.getScale();
	sf::Vector2f origin = rectSprite.getOrigin();
	sf::Vector2f pos = rectSprite.getPosition();

	float w = bounds.size.x * std::abs(scale.x);
	float h = bounds.size.y * std::abs(scale.y);

	float l = pos.x - origin.x * std::abs(scale.x);
	float t = pos.y - origin.y * std::abs(scale.y);
	float r = l + w;
	float b = t + h;

	float fx = std::clamp(c.x, l, r);
	float fy = std::clamp(c.y, t, b);

	float dx = c.x - fx;
	float dy = c.y - fy;
	float distSq = dx * dx + dy * dy;

	if (distSq > 1e-8f) {
		float dist = std::sqrt(distSq);
		if (dist >= rho) {
			return {0.f, 0.f};
		}
		float overlap = rho - dist;
		return {(dx / dist) * overlap, (dy / dist) * overlap};
	}

	float penLeft   = (c.x - l) + rho;
	float penRight  = (r - c.x) + rho;
	float penTop    = (c.y - t) + rho;
	float penBottom = (b - c.y) + rho;

	float minPen = std::min({penLeft, penRight, penTop, penBottom});

	if (minPen == penLeft)   return {-penLeft, 0.f};
	if (minPen == penRight)  return { penRight, 0.f};
	if (minPen == penTop)    return { 0.f, -penTop};
	return { 0.f,  penBottom};
}

void drawWorld(sf::RenderWindow& window, const Player& mario, const Player& luigi) {
	for (const auto& tile : tiles)
		window.draw(tile);
	if (hasStar) {
		window.draw(starSprite);
		window.draw(mario.arrowSprite);
		window.draw(luigi.arrowSprite);
	}
	window.draw(mario.sprite);
	window.draw(luigi.sprite);
}

void handleMovement(Player& player) {
	player.input = sf::Vector2f(0.f, 0.f);

	if (sf::Keyboard::isKeyPressed(player.leftButton)) {
		player.input.x -= 1.f;
	}
	if (sf::Keyboard::isKeyPressed(player.rightButton)) {
		player.input.x += 1.f;
	}
	if (sf::Keyboard::isKeyPressed(player.downButton)) {
		player.input.y += 1.f;
	}
	if (sf::Keyboard::isKeyPressed(player.upButton)) {
		player.input.y -= 1.f;
	}

	// Normalize diagonal movement so diagonal speed matches cardinal speed
	float len = std::hypot(player.input.x, player.input.y);
	if (len > 0.f) {
		player.input /= len;
	}

	sf::Vector2f targetVelocity = player.input * maxSpeed;
	float rate = (len > 0.f) ? accelRate : deceleration;
	float blend = std::clamp(rate * deltaTime, 0.f, 1.f);

	player.velocity.x = lerp(player.velocity.x, targetVelocity.x, blend);
	player.velocity.y = lerp(player.velocity.y, targetVelocity.y, blend);

	player.sprite.move(player.velocity * deltaTime);

	// Orbiting arrow pointing from player toward starSprite
	if (hasStar) {
		float orbitRadius = 60.f;

		sf::FloatRect arrowBounds = player.arrowSprite.getLocalBounds();
		player.arrowSprite.setOrigin({arrowBounds.size.x * 0.5f, arrowBounds.size.y * 0.5f});

		sf::Vector2f playerPos = player.sprite.getPosition();
		sf::Vector2f targetPos = starSprite.getPosition();
		float dx = targetPos.x - playerPos.x;
		float dy = targetPos.y - playerPos.y;

		float dist = std::hypot(dx, dy);
		if (dist > 0.001f) {
			float nx = dx / dist;
			float ny = dy / dist;
			float radians = std::atan2(ny, nx);

			player.arrowSprite.setPosition({playerPos.x + nx * orbitRadius,
											playerPos.y + ny * orbitRadius});
			player.arrowSprite.setRotation(sf::radians(radians));
		}
	}

	// Tile collision
	if (player.rectCollision) {
		for (const auto& tile : tiles) {
			collideSprite(player.sprite, tile);
		}
	} else {
		for (const auto& tile : tiles) {
			sf::Vector2f sep = resolveCircleRectSeparation(player.sprite.getPosition(), 20.f, tile);
			player.sprite.move(sep);
		}
	}
}

void handleCamera(Player& player) {
	float playerX = player.sprite.getPosition().x;
	float leftBound = player.cameraPos - pushWindow;
	float rightBound = player.cameraPos + pushWindow;

	float targetX = player.cameraPos;
	if (playerX < leftBound) {
		targetX = playerX + pushWindow;
	} else if (playerX > rightBound) {
		targetX = playerX - pushWindow;
	}

	float blend = std::clamp(8.f * deltaTime, 0.f, 1.f);
	player.cameraPos = lerp(player.cameraPos, targetX, blend);
	player.view.setCenter(sf::Vector2f(player.cameraPos, cameraY));
}

void restartLevel(Player& mario, Player& luigi, sf::View& mainView) {
	mario.sprite.setPosition({300.f, 300.f});
	mario.velocity = {0.f, 0.f};
	mario.cameraPos = defaultCameraPos;
	mario.cameraSpeed = 0.f;
	mario.view.setCenter({mario.cameraPos, cameraY});

	luigi.sprite.setPosition({400.f, 300.f});
	luigi.velocity = {0.f, 0.f};
	luigi.cameraPos = defaultCameraPos;
	luigi.cameraSpeed = 0.f;
	luigi.view.setCenter({luigi.cameraPos, cameraY});

	lastCameraPos = defaultCameraPos;
	mainView.setCenter({defaultCameraPos, screenHeight / 2.f});
	useMainCamera = true;

	goalReached = false;
	goalTimer = 0.f;

	currentLevelIndex = (currentLevelIndex + 1) % levelPaths.size();
	if (!generateTiles(levelPaths[currentLevelIndex])) {
		std::cerr << "Failed to open level file: " << levelPaths[currentLevelIndex] << "\n";
	}
}

bool collideSprite(sf::Sprite& mover, const sf::Sprite& obstacle) {
	sf::FloatRect mBounds = mover.getLocalBounds();
	sf::Vector2f mScale = mover.getScale();
	sf::Vector2f mOrigin = mover.getOrigin();
	sf::Vector2f mPos = mover.getPosition();

	float mW = mBounds.size.x * std::abs(mScale.x);
	float mH = mBounds.size.y * std::abs(mScale.y);
	float mLeft = mPos.x - mOrigin.x * std::abs(mScale.x);
	float mTop = mPos.y - mOrigin.y * std::abs(mScale.y);

	sf::FloatRect oBounds = obstacle.getLocalBounds();
	sf::Vector2f oScale = obstacle.getScale();
	sf::Vector2f oOrigin = obstacle.getOrigin();
	sf::Vector2f oPos = obstacle.getPosition();

	float oW = oBounds.size.x * std::abs(oScale.x);
	float oH = oBounds.size.y * std::abs(oScale.y);
	float oLeft = oPos.x - oOrigin.x * std::abs(oScale.x);
	float oTop = oPos.y - oOrigin.y * std::abs(oScale.y);

	float mCenterX = mLeft + mW * 0.5f;
	float mCenterY = mTop + mH * 0.5f;
	float oCenterX = oLeft + oW * 0.5f;
	float oCenterY = oTop + oH * 0.5f;

	float deltaX = mCenterX - oCenterX;
	float deltaY = mCenterY - oCenterY;

	float penX = (mW + oW) * 0.5f - std::abs(deltaX);
	float penY = (mH + oH) * 0.5f - std::abs(deltaY);

	if (penX > 0.f && penY > 0.f) {
		if (penX < penY) {
			float pushX = (deltaX < 0.f) ? -penX : penX;
			mover.move({ pushX, 0.f });
		} else {
			float pushY = (deltaY < 0.f) ? -penY : penY;
			mover.move({ 0.f, pushY });
		}
		return true;
	}

	return false;
}

void updateCameraMode(Player& mario, Player& luigi, sf::View& mainView) {
	// Center mainView between both players' cameras
	lastCameraPos = 0.5f * (mario.cameraPos + luigi.cameraPos);
	lastCameraPos = std::max(lastCameraPos, screenWidth / 2.f);
	mainView.setCenter(sf::Vector2f(lastCameraPos, screenHeight / 2.f));

	if (!autoSplitScreen) {
		return;
	}

	float marioX = mario.sprite.getPosition().x;
	float luigiX = luigi.sprite.getPosition().x;

	// Split based on how far apart Mario and Luigi are from each other
	float separation = std::abs(marioX - luigiX);
	float splitDistance = 1100.f; // Lower = splits sooner, Higher = stays combined longer

	if (separation > splitDistance) {
		if (luigiX >= marioX) {
			mario.view.setViewport(sf::FloatRect({0.f, 0.f}, {0.5f, 1.f}));
			luigi.view.setViewport(sf::FloatRect({0.5f, 0.f}, {0.5f, 1.f}));
		} else {
			luigi.view.setViewport(sf::FloatRect({0.f, 0.f}, {0.5f, 1.f}));
			mario.view.setViewport(sf::FloatRect({0.5f, 0.f}, {0.5f, 1.f}));
		}
		useMainCamera = false;
	} else {
		useMainCamera = true;
	}
}

bool generateTiles(const std::string& path) {
	tiles.clear();
	hasStar = false;
	float tileXOffset = 0.f;
	float tileYOffset = 0.f;

	std::ifstream levelFile(path);
	if (!levelFile.is_open()) {
		return false;
	}

	std::string lineText;
	while (std::getline(levelFile, lineText)) {
		if (!lineText.empty() && lineText.back() == '\r') {
			lineText.pop_back();
		}

		for (char c : lineText) {
			if (c == '#') {
				sf::Sprite s(brickTexture);
				s.setPosition(sf::Vector2f(tileXOffset, tileYOffset));
				tiles.push_back(s);
			} else if (c == 's') {
				starSprite.setTexture(starTexture, true);
				starSprite.setPosition(sf::Vector2f(tileXOffset, tileYOffset));
				hasStar = true;
			}

			tileXOffset += tileSize;
		}

		tileXOffset = 0.f;
		tileYOffset += tileSize;
	}

	return true;
}

bool loadTextures() {
	if (!groundTexture.loadFromFile("src/sprites/Ground.png"))
		return false;
	if (!questionTexture.loadFromFile("src/sprites/Question.png"))
		return false;
	if (!brickTexture.loadFromFile("src/sprites/Brick.png"))
		return false;
	if (!skyTexture.loadFromFile("src/sprites/Sky.png"))
		return false;
	if (!luigiTexture.loadFromFile("src/sprites/roundCat.png"))
		return false;
	if (!marioTexture.loadFromFile("src/sprites/Mario.png"))
		return false;
	if (!starTexture.loadFromFile("src/sprites/star.png"))
		return false;
	if (!arrowTexture.loadFromFile("src/sprites/arrow.png"))
		return false;
	return true;
}