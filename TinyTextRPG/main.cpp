#include <iostream>
#include <vector>
#include <string>
#include <random>
#include <algorithm>
#include <memory>

// Forward declarations
class Card;
class Character;
class Player;
class Enemy;
class Equipment;
class Game;

// Random number generator setup
std::random_device rd;
std::mt19937 gen(rd());

// Utility functions
int rollDice(int min, int max) {
    std::uniform_int_distribution<> distr(min, max);
    return distr(gen);
}

// Card class to represent protocols
class Card {
private:
    std::string name;
    std::string description;
    std::string attribute;    // Which attribute affects this card
    int basePower;            // Base effect value
    bool isAttack;            // Is this an attack or defense/utility card?
    bool drawCard;            // Does this card allow drawing another?

public:
    Card(std::string name, std::string desc, std::string attr, int power, bool attack, bool draw = false)
        : name(name), description(desc), attribute(attr), basePower(power), isAttack(attack), drawCard(draw) {
    }

    std::string getName() const { return name; }
    std::string getDescription() const { return description; }
    bool isAttackCard() const { return isAttack; }
    bool doesDrawCard() const { return drawCard; }

    int calculatePower(const Character& character) const;  // Implemented after Character class

    void display(int index) const {
        std::cout << index << ". [" << name << "]" << std::string(15 - name.length(), ' ') << "| " << description << std::endl;
    }
};

// Equipment class
class Equipment {
private:
    std::string name;
    std::string attribute;    // Which attribute this boosts
    int bonus;                // Bonus amount

public:
    Equipment(std::string name, std::string attr, int bonus)
        : name(name), attribute(attr), bonus(bonus) {
    }

    std::string getName() const { return name; }
    std::string getAttribute() const { return attribute; }
    int getBonus() const { return bonus; }

    std::string getDisplayText() const {
        return name + " (+" + std::to_string(bonus) + " " + attribute + ")";
    }
};

// Base Character class
class Character {
protected:
    std::string name;
    int maxLifeSupport;
    int currentLifeSupport;
    std::vector<std::string> statusEffects;

    // Character attributes
    int technology;           // TEK - Technical skills
    int science;              // SCI - Scientific knowledge
    int adaptability;         // ADT - Adaptability

    Equipment* equippedItem;  // Currently equipped item

public:
    Character(std::string name, int ls, int tek, int sci, int adt)
        : name(name), maxLifeSupport(ls), currentLifeSupport(ls),
        technology(tek), science(sci), adaptability(adt), equippedItem(nullptr) {
    }

    virtual ~Character() {}

    std::string getName() const { return name; }
    int getMaxLS() const { return maxLifeSupport; }
    int getCurrentLS() const { return currentLifeSupport; }
    int getTEK() const { return technology + (equippedItem && equippedItem->getAttribute() == "TEK" ? equippedItem->getBonus() : 0); }
    int getSCI() const { return science + (equippedItem && equippedItem->getAttribute() == "SCI" ? equippedItem->getBonus() : 0); }
    int getADT() const { return adaptability + (equippedItem && equippedItem->getAttribute() == "ADT" ? equippedItem->getBonus() : 0); }

    const std::vector<std::string>& getStatusEffects() const { return statusEffects; }

    void takeDamage(int amount) {
        currentLifeSupport = std::max(0, currentLifeSupport - amount);
    }

    void heal(int amount) {
        currentLifeSupport = std::min(maxLifeSupport, currentLifeSupport + amount);
    }

    void addStatusEffect(const std::string& effect) {
        statusEffects.push_back(effect);
    }

    void clearStatusEffects() {
        statusEffects.clear();
    }

    void equipItem(Equipment* item) {
        equippedItem = item;
    }

    Equipment* getEquippedItem() const {
        return equippedItem;
    }

    bool isAlive() const {
        return currentLifeSupport > 0;
    }

    virtual void displayStats() const = 0;
};

// Now we can implement the Card's calculate power method
int Card::calculatePower(const Character& character) const {
    if (attribute == "TEK") {
        return basePower + character.getTEK();
    }
    else if (attribute == "SCI") {
        return basePower * character.getSCI();
    }
    else if (attribute == "ADT") {
        return basePower + character.getADT();
    }
    return basePower; // Default case
}

// Player character class
class Player : public Character {
private:
    std::vector<Card> deck;           // All available cards
    std::vector<Card> hand;           // Current hand
    std::vector<Equipment> inventory; // Available equipment

public:
    Player(std::string name, int ls, int tek, int sci, int adt)
        : Character(name, ls, tek, sci, adt) {
    }

    void addCardToDeck(const Card& card) {
        deck.push_back(card);
    }

    void addEquipment(const Equipment& item) {
        inventory.push_back(item);
    }

    void drawInitialHand(int handSize) {
        hand.clear();
        auto shuffledDeck = deck; // Copy deck
        std::shuffle(shuffledDeck.begin(), shuffledDeck.end(), gen);

        for (int i = 0; i < std::min(handSize, static_cast<int>(shuffledDeck.size())); ++i) {
            hand.push_back(shuffledDeck[i]);
        }
    }

    void drawCard() {
        if (deck.size() > hand.size()) {
            // For simplicity, just add a random card from the deck that's not in hand
            std::vector<Card> availableCards;
            for (const auto& card : deck) {
                bool inHand = false;
                for (const auto& handCard : hand) {
                    if (handCard.getName() == card.getName()) {
                        inHand = true;
                        break;
                    }
                }
                if (!inHand) {
                    availableCards.push_back(card);
                }
            }

            if (!availableCards.empty()) {
                int index = rollDice(0, availableCards.size() - 1);
                hand.push_back(availableCards[index]);
                std::cout << "Drew card: " << availableCards[index].getName() << std::endl;
            }
        }
    }

    void displayHand() const {
        std::cout << "\n-----------------------------------------------------------" << std::endl;
        std::cout << "YOUR PROTOCOL OPTIONS:" << std::endl;
        std::cout << "-----------------------------------------------------------" << std::endl;

        for (size_t i = 0; i < hand.size(); ++i) {
            hand[i].display(i + 1);

            // Display potential effect based on attributes
            if (hand[i].isAttackCard()) {
                std::cout << "                     | ";
                if (hand[i].getName() == "Ionic Pulse") {
                    std::cout << "SCI=" << getSCI() << ", Damage potential: " << hand[i].calculatePower(*this) << std::endl;
                }
                else {
                    std::cout << "TEK=" << getTEK() << ", Damage potential: " << hand[i].calculatePower(*this) << std::endl;
                }
            }
            else {
                std::cout << "                     | ";
                std::cout << "ADT=" << getADT() << ", Block potential: " << hand[i].calculatePower(*this) << std::endl;
            }
            std::cout << std::endl;
        }
    }

    void displayStats() const override {
        std::cout << "[" << name << "]" << std::string(28 - name.length(), ' ');
        std::cout << "LS: " << currentLifeSupport << "/" << maxLifeSupport << std::endl;

        std::cout << "TEK: " << getTEK() << "  SCI: " << getSCI() << "  ADT: " << getADT();

        if (equippedItem) {
            std::cout << "           EQUIPPED: " << equippedItem->getDisplayText() << std::endl;
        }
        else {
            std::cout << "           NO EQUIPMENT" << std::endl;
        }
    }

    void displayInventory() const {
        std::cout << "\n-----------------------------------------------------------" << std::endl;
        std::cout << "YOUR EQUIPMENT:" << std::endl;
        std::cout << "-----------------------------------------------------------" << std::endl;

        for (size_t i = 0; i < inventory.size(); ++i) {
            std::cout << i + 1 << ". " << inventory[i].getDisplayText();
            if (equippedItem && equippedItem->getName() == inventory[i].getName()) {
                std::cout << " [EQUIPPED]";
            }
            std::cout << std::endl;
        }
    }

    bool playCard(int index, Character& target) {
        if (index < 1 || index > static_cast<int>(hand.size())) {
            return false;
        }

        const Card& selectedCard = hand[index - 1];
        int power = selectedCard.calculatePower(*this);

        if (selectedCard.isAttackCard()) {
            std::cout << ">>> " << name << " uses " << selectedCard.getName() << "!" << std::endl;

            // Check for critical hit (20% chance)
            bool critical = (rollDice(1, 100) <= 20);
            if (critical) {
                power = static_cast<int>(power * 1.5);
                std::cout << ">>> CRITICAL HIT! " << power << " DAMAGE TO " << target.getName() << " <<<" << std::endl;
            }
            else {
                std::cout << ">>> " << power << " DAMAGE TO " << target.getName() << " <<<" << std::endl;
            }

            target.takeDamage(power);

            // Some attack cards have status effects
            if (selectedCard.getName() == "Ionic Pulse") {
                target.addStatusEffect("S"); // Stunned
                std::cout << target.getName() << " is now STUNNED!" << std::endl;
            }
        }
        else if (selectedCard.getName() == "Shield Matrix") {
            std::cout << ">>> " << name << " deploys " << selectedCard.getName() << "!" << std::endl;
            std::cout << ">>> " << name << " gains " << power << " points of shield protection! <<<" << std::endl;
            // In a more complex game, we'd add shield points here
        }

        // Draw a card if the played card has that ability
        if (selectedCard.doesDrawCard()) {
            drawCard();
        }

        // Remove the played card from hand
        hand.erase(hand.begin() + (index - 1));

        return true;
    }

    const std::vector<Card>& getHand() const {
        return hand;
    }

    int getDeckSize() const {
        return deck.size();
    }

    void equipItemFromInventory(int index) {
        if (index >= 0 && index < static_cast<int>(inventory.size())) {
            equipItem(&inventory[index]);
            std::cout << "Equipped: " << inventory[index].getDisplayText() << std::endl;
        }
    }
};

// Enemy character class
class Enemy : public Character {
private:
    std::vector<Card> actions; // Possible enemy actions

public:
    Enemy(std::string name, int ls, int tek, int sci, int adt)
        : Character(name, ls, tek, sci, adt) {
    }

    void addAction(const Card& action) {
        actions.push_back(action);
    }

    void performAction(Character& target) {
        if (actions.empty() || !isAlive()) return;

        // Skip turn if stunned
        for (const auto& status : statusEffects) {
            if (status == "S") {
                std::cout << name << " is stunned and cannot act this cycle!" << std::endl;
                // Remove stun for next turn
                auto it = std::find(statusEffects.begin(), statusEffects.end(), "S");
                if (it != statusEffects.end()) {
                    statusEffects.erase(it);
                }
                return;
            }
        }

        // Choose a random action
        int actionIndex = rollDice(0, actions.size() - 1);
        const Card& selectedCard = actions[actionIndex];
        int power = selectedCard.calculatePower(*this);

        std::cout << ">>> " << name << " uses " << selectedCard.getName() << "!" << std::endl;

        if (selectedCard.isAttackCard()) {
            std::cout << ">>> " << power << " DAMAGE TO " << target.getName() << " <<<" << std::endl;
            target.takeDamage(power);
        }
        else {
            std::cout << ">>> " << name << " prepares defenses!" << std::endl;
        }

        // Apply radiation damage if enemy has that status
        for (const auto& status : statusEffects) {
            if (status == "R") {
                int radiationDamage = rollDice(1, 3);
                std::cout << name << " takes " << radiationDamage << " radiation damage!" << std::endl;
                takeDamage(radiationDamage);
                break;
            }
        }
    }

    void displayStats() const override {
        std::cout << "[" << name << "]" << std::endl;
        std::cout << "LS: " << currentLifeSupport << "/" << maxLifeSupport << std::endl;

        std::cout << "STATUS: ";
        if (statusEffects.empty()) {
            std::cout << "None";
        }
        else {
            for (const auto& effect : statusEffects) {
                std::cout << "[" << effect << "]";
            }
        }
        std::cout << std::endl;
    }
};

// Game class to manage the game flow
class Game {
private:
    Player player;
    std::vector<Enemy> enemies;
    int currentEncounter;
    std::vector<Equipment> availableEquipment;
    std::vector<Card> availableCards;
    int currentEnemyIndex;

public:
    Game(const Player& p) : player(p), currentEncounter(1), currentEnemyIndex(0) {}

    void addEnemy(const Enemy& enemy) {
        enemies.push_back(enemy);
    }

    void addAvailableEquipment(const Equipment& equipment) {
        availableEquipment.push_back(equipment);
    }

    void addAvailableCard(const Card& card) {
        availableCards.push_back(card);
    }

    void offerReward() {
        std::cout << "\n===========================================================\n";
        std::cout << "ENCOUNTER COMPLETE! Choose your reward:\n";
        std::cout << "===========================================================\n";

        // Pick a random piece of equipment
        Equipment randomEquipment = availableEquipment[rollDice(0, availableEquipment.size() - 1)];
        std::cout << "1. Equipment: " << randomEquipment.getDisplayText() << std::endl;

        // Pick a random card
        Card randomCard = availableCards[rollDice(0, availableCards.size() - 1)];
        std::cout << "2. Protocol: " << randomCard.getName() << " - " << randomCard.getDescription() << std::endl;

        int choice;
        std::cout << "\nEnter your choice (1 or 2): ";
        std::cin >> choice;

        if (choice == 1) {
            player.addEquipment(randomEquipment);
            std::cout << "You acquired: " << randomEquipment.getDisplayText() << std::endl;
        }
        else if (choice == 2) {
            player.addCardToDeck(randomCard);
            std::cout << "You added " << randomCard.getName() << " to your protocol deck!" << std::endl;
        }
    }

    bool runEncounter() {
        if (currentEnemyIndex >= static_cast<int>(enemies.size())) {
            std::cout << "You've completed all encounters! Game over!" << std::endl;
            return false;
        }

        Enemy& currentEnemy = enemies[currentEnemyIndex];

        std::cout << "\n===========================================================\n";
        std::cout << "STELLAR EXPLORER - ENCOUNTER #" << currentEncounter << "          PROTOCOLS: " << player.getDeckSize() << "\n";
        std::cout << "===========================================================\n";

        player.displayStats();
        std::cout << std::endl;
        currentEnemy.displayStats();

        player.drawInitialHand(4); // Draw 4 cards for this encounter

        // Combat loop
        bool playerTurn = true;
        while (player.isAlive() && currentEnemy.isAlive()) {
            if (playerTurn) {
                // Player's turn
                player.displayHand();

                std::cout << "\n-----------------------------------------------------------" << std::endl;
                std::cout << "Enter protocol number to deploy or type 'end' to end cycle: ";

                std::string input;
                std::cin >> input;

                if (input == "end") {
                    playerTurn = false;
                    std::cout << "\nEnding your cycle...\n" << std::endl;
                }
                else if (input == "equip") {
                    // Equipment management
                    player.displayInventory();
                    std::cout << "Select equipment to equip (0 to cancel): ";
                    int equipIndex;
                    std::cin >> equipIndex;
                    if (equipIndex > 0) {
                        player.equipItemFromInventory(equipIndex - 1);
                    }
                }
                else {
                    try {
                        int cardIndex = std::stoi(input);
                        if (player.playCard(cardIndex, currentEnemy)) {
                            // If hand is empty, end turn
                            if (player.getHand().empty()) {
                                playerTurn = false;
                                std::cout << "\nOut of protocols! Ending your cycle...\n" << std::endl;
                            }
                        }
                        else {
                            std::cout << "Invalid protocol number!" << std::endl;
                        }
                    }
                    catch (std::exception&) {
                        std::cout << "Invalid input! Enter a number or 'end'." << std::endl;
                    }
                }
            }
            else {
                // Enemy's turn
                std::cout << "\n-----------------------------------------------------------" << std::endl;
                std::cout << "ENEMY CYCLE" << std::endl;
                std::cout << "-----------------------------------------------------------" << std::endl;

                currentEnemy.performAction(player);
                playerTurn = true; // Back to player's turn

                std::cout << "\n===========================================================\n";
                std::cout << "STELLAR EXPLORER - ENCOUNTER #" << currentEncounter << "          PROTOCOLS: " << player.getDeckSize() << "\n";
                std::cout << "===========================================================\n";

                player.displayStats();
                std::cout << std::endl;
                currentEnemy.displayStats();
            }
        }

        // Check outcome
        if (player.isAlive()) {
            std::cout << "\nYou defeated " << currentEnemy.getName() << "!" << std::endl;
            offerReward();
            currentEnemyIndex++;
            currentEncounter++;
            return true;
        }
        else {
            std::cout << "\nYou were defeated by " << currentEnemy.getName() << "!" << std::endl;
            return false;
        }
    }

    void startGame() {
        std::cout << "Welcome to Stellar Explorer RPG!" << std::endl;
        std::cout << "You are a brave science officer exploring the unknown reaches of space." << std::endl;
        std::cout << "Prepare for your first encounter..." << std::endl;

        while (runEncounter()) {
            // Continue to next encounter
        }

        std::cout << "\nGame Over! You completed " << (currentEncounter - 1) << " encounters." << std::endl;
    }
};

int main() {
    // Create player
    Player player("Science Officer", 100, 6, 7, 4);

    // Initial equipment
    Equipment scanner("Scanner", "TEK", 1);
    player.addEquipment(scanner);
    player.equipItemFromInventory(0);

    // Create player's initial deck
    Card laserBurst("Laser Burst", "Deal damage equal to TEK + 4", "TEK", 4, true);
    Card shieldMatrix("Shield Matrix", "Block damage equal to ADT + 5", "ADT", 5, false);
    Card ionicPulse("Ionic Pulse", "Deal damage equal to SCI × 2", "SCI", 2, true);
    Card rapidScan("Rapid Scan", "Deal TEK damage and draw a protocol", "TEK", 1, true, true);

    player.addCardToDeck(laserBurst);
    player.addCardToDeck(laserBurst); // Add some duplicates for the deck
    player.addCardToDeck(shieldMatrix);
    player.addCardToDeck(shieldMatrix);
    player.addCardToDeck(ionicPulse);
    player.addCardToDeck(rapidScan);

    // Create game instance
    Game game(player);

    // Create enemies
    Enemy crystallineEntity("Crystalline Entity", 65, 5, 3, 6);
    crystallineEntity.addAction(Card("Crystal Shard", "Deal damage equal to TEK + 3", "TEK", 3, true));
    crystallineEntity.addAction(Card("Refraction", "Block incoming damage", "ADT", 4, false));
    game.addEnemy(crystallineEntity);

    Enemy cosmicAnomaly("Cosmic Anomaly", 80, 4, 8, 3);
    cosmicAnomaly.addAction(Card("Gravity Well", "Deal damage equal to SCI + 2", "SCI", 2, true));
    cosmicAnomaly.addAction(Card("Time Distortion", "Reduce enemy effectiveness", "SCI", 3, false));
    game.addEnemy(cosmicAnomaly);

    Enemy renegadeBot("Renegade Bot", 90, 7, 2, 6);
    renegadeBot.addAction(Card("Laser Array", "Deal damage equal to TEK + 5", "TEK", 5, true));
    renegadeBot.addAction(Card("Shield Generator", "Create defensive barrier", "ADT", 6, false));
    game.addEnemy(renegadeBot);

    // Add available equipment for rewards
    game.addAvailableEquipment(Equipment("Phase Disruptor", "SCI", 2));
    game.addAvailableEquipment(Equipment("Quantum Stabilizer", "ADT", 2));
    game.addAvailableEquipment(Equipment("Neural Interface", "TEK", 2));
    game.addAvailableEquipment(Equipment("Gravitational Lens", "SCI", 3));
    game.addAvailableEquipment(Equipment("Adaptive Exoskeleton", "ADT", 3));
    game.addAvailableEquipment(Equipment("Precision Tools", "TEK", 3));

    // Add available cards for rewards
    game.addAvailableCard(Card("Plasma Beam", "Deal damage equal to TEK + 6", "TEK", 6, true));
    game.addAvailableCard(Card("Nanite Swarm", "Deal damage equal to SCI + 5", "SCI", 5, true));
    game.addAvailableCard(Card("Emergency Protocols", "Block damage equal to ADT + 7", "ADT", 7, false));
    game.addAvailableCard(Card("Tactical Analysis", "Deal TEK damage and draw two protocols", "TEK", 1, true, true));
    game.addAvailableCard(Card("Quantum Torpedo", "Deal damage equal to SCI × 3", "SCI", 3, true));

    // Start the game
    game.startGame();

    return 0;
}