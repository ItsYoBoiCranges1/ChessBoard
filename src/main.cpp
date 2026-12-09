#include <FastLED.h>
#include <bitset>
#include <array>
#include <vector>
#include <deque>
#include <Arduino.h>

#include <BStandard.h>

#define DATA_PIN D6

//74HC595 connections
const int latch_clock = D4; //pin12 on 74HC595
const int shift_clock = D5; //pin11 on 74HC595
const int serial_data_Input_A = D3; //pin14 on 74HC595
const int reset = D8;

//74HC165 connections
int sh_ld = D0;//pin1 on 74HC165
int sh_inh = D10;//pin15 on 74HC165
int nQH = D7;//pin7 on 74HC165
int clk = D2;//pin2 on 74HC165

enum InputBehavior{
    rising,
    falling
};

struct InputState{//used in hall array and chess now what do we do about that?
  Point point;
  InputBehavior behavior;

  InputState(Point _point, InputBehavior _behavior){
    point = _point;
    behavior = _behavior;

    Serial.print(" point changed: ");
    point.print();

    if(behavior == InputBehavior::rising){
      Serial.println(" rising");
    }else{
      Serial.println(" falling");
    }
  }

  bool operator==(const InputState& other) const{
    return (point == other.point) && (behavior == other.behavior);
  }
};

class HallArray{
    public:

    std::array<std::bitset<8>, 8> current;//stored in hallArray
    std::array<std::bitset<8>, 8> previous;//stored in hallArray

    private:

    void setColumn(int columNum){

      uint8_t columnBit[8] = {1,2,4,8,16,32,64,128};

      uint8_t selectedColumnBit;

      selectedColumnBit = columnBit[columNum];

      delayMicroseconds(5000);
     
      digitalWrite(latch_clock, LOW);
     
      shiftOut(serial_data_Input_A, shift_clock, MSBFIRST, selectedColumnBit);

      digitalWrite(latch_clock, HIGH);

      delayMicroseconds(5000);
    }
   
    std::bitset<8> getRowState(){

      digitalWrite(sh_ld, LOW);
      delayMicroseconds(50);
      digitalWrite(sh_ld, HIGH);
      delayMicroseconds(50);
     
      digitalWrite(sh_inh, LOW);

      std::bitset<8> row;

      for(int y = 0; y < 8; y++){//reading and shifting out next bit from 74HC165
        row[y] = digitalRead(nQH);
        digitalWrite(clk, HIGH);
        digitalWrite(clk, LOW);
      }

      digitalWrite(sh_inh, HIGH);
   
      return row;
    }

    std::array<std::bitset<8>, 8> read(){

      std::array<std::bitset<8>, 8> state;

      for(int x = 0; x < 8; x++){

        setColumn(x);

        delayMicroseconds(125);

        state[x] = getRowState();
      }
      return state;
    }

    public:

    std::vector<InputState> getInputChanges(){//goes to HallArray

    std::vector<InputState> state;
    InputBehavior behavior;

    current = read();

    for(int x = 0; x < 8; x++){
      for(int y = 0; y < 8; y++){
        if(current[x][y] != previous[x][y]){
          if(current[x][y] > previous[x][y]){
            behavior = rising;
          }else{
            behavior = falling;
          }
          state.push_back(InputState(Point(x +1,y +1),behavior));
        }
      }
    }

    previous = current;

    return state;
  }
  };

std::vector<Point> generateDiagnalLine(Point start, int xMod, int yMod){
  std::vector<Point> line;

  int pointX = start.x;
  int pointY = start.y;
  bool pathIsValid = true;

  while(pathIsValid){

    pointX = pointX + xMod;
    pointY = pointY + yMod;

    Point testPoint(pointX, pointY);

    if(testPoint.inBounds()){

      line.push_back(testPoint);

    }else{
      pathIsValid = false;
    }
  }

  return line;
}

std::vector<Point> generateStraightLine(Point start, Point stop, bool isEndInclusive){

  int xMod = 0;
  int yMod = 0;
  int pointAmount = 0;

  if(start.x == stop.x){

    if(start.y > stop.y){
      yMod = -1;
    }else{
      yMod = 1;
    }
    pointAmount = abs(start.y - stop.y);

  }else if(start.y == stop.y){

    if(start.x > stop.x){
      xMod = -1;
    }else{
      xMod = 1;
    }

    pointAmount = abs(start.x - stop.x);
  }

  std::vector<Point> points;
  int pointX = start.x;
  int pointY = start.y;

  if((pointAmount >= 0) ){
    for(int i = 1; i <= pointAmount; i++){

      pointX = pointX + xMod;
      pointY = pointY + yMod;

      Point testPoint(pointX, pointY);
      bool isValidPoint = false;

      if(testPoint.inBounds()){
        isValidPoint = true;

        if(!isEndInclusive){
          if((testPoint == start) || (testPoint == stop)){
            isValidPoint = false;
          }
        }        
      }

      if(isValidPoint){
        points.push_back(testPoint);
      }
    }
  }

  return points;
}

std::vector<Point> generateConcentricRing(Point center, int step){
  std::vector<Point> ring;
  std::vector<Point> points;

  points.push_back(Point(center.x + step, center.y + step));
  points.push_back(Point(center.x - step, center.y + step));
  points.push_back(Point(center.x - step, center.y - step));
  points.push_back(Point(center.x + step, center.y - step));

  std::vector<Point> sideA = generateStraightLine(points[0], points[1], false);
  std::vector<Point> sideB = generateStraightLine(points[1], points[2], false);
  std::vector<Point> sideC = generateStraightLine(points[2], points[3], false);
  std::vector<Point> sideD = generateStraightLine(points[3], points[0], false);

  if(sideA.size() > 0){
    points.insert(points.end(), sideA.begin(), sideA.end());
  }

  if(sideB.size() > 0){
    points.insert(points.end(), sideB.begin(), sideB.end());
  }

  if(sideC.size() > 0){
    points.insert(points.end(), sideC.begin(), sideC.end());
  }

  if(sideD.size() > 0){
    points.insert(points.end(), sideD.begin(), sideD.end());
  }

  for(int i = 0; i < points.size(); i++){

    if(points[i].inBounds()){
      ring.push_back(points[i]);
    }
  }

  return ring;
}

std::vector<std::vector<Point>> generateConcentricRings(Point center){
  std::vector<std::vector<Point>> rings;

  for(int i = 0; i < 8; i++){

    std::vector<Point> ring = generateConcentricRing(center, i);

    if(ring.size() > 0){

      rings.push_back(ring);
    }else{
      break;
    }
  }
  return rings;
}

int getLedAddress(Point point){//sets leds layed out in a zigzag fashion

  int x = point.x;
  int y = point.y;

  int ledArrayPos = ((y - 1) * 8);

  if(y % 2 == 0){
    ledArrayPos = ledArrayPos + (8 - x);
  }else{
    ledArrayPos = ledArrayPos + (x - 1);
  }
  return ledArrayPos;
}

void setLedColor(Point point, CRGB color, CRGB leds[64]){

  int ledAddress = getLedAddress(point);

  leds[ledAddress] = color;
}

void clearDisplay(CRGB leds[64]){
  for(int i = 0; i < 64; i++){
    leds[i] = CRGB::Black;
  }
}

namespace bGames{
    namespace Chess{

      enum Team{
        RED,
        BLUE,
        NONE
      };

      struct Move{

        enum Type{
          UNDO,
          UNCONTESTED,
          CONTESTED,
          CASTLE
      };

      Type type;
      Point position;

      Move(){}

      Move(Point _position, Type _type){
        position = _position;
        type = _type;
      }

      bool operator==(const Move& other) const{
        return (type == other.type) && (position == other.position);
      }

      bool operator!=(const Move& other) const{
        return (type != other.type) || (position != other.position);
      }

      void print(){

        position.print();

        Serial.print(" ");

        switch(type){
          case UNCONTESTED:

            Serial.println("UNCONTESTED");

          break;

          case CONTESTED:

            Serial.println("CONTESTED");

          break;
        }
      }
    };

      struct Piece{

        enum Type{
          PAWN,//complete
          KNIGHT,//complete
          BISHOP,//complete
          ROOK,//complete
          QUEEN,//complete
          KING,
          NONE
      };

        Type type;
        std::vector<Move> moves;
        Team team;
        bool isFirstMove = true;

        /**/
        Piece(Type _type, Team _team) : type(_type), team(_team) {}
        Piece() = default;
        Piece(const Piece& other) = default;
        Piece(Piece&& other) noexcept = default;
        Piece& operator=(const Piece& other) = default;
        Piece& operator=(Piece&& other) noexcept = default;
        ~Piece() = default;

        Piece(Piece _piece, std::vector<Move> _moves){

          type = _piece.type;
          team = _piece.team;
          isFirstMove = _piece.isFirstMove;

          moves = _moves;
        }

        bool operator==(const Piece& other) const{
          return (type == other.type) && (team == other.team);
        }

        void removePath(){
            moves.clear();
        }

        void printPath(){
          for(int i = 0 ; i < moves.size(); i++){
            moves[i].print();      
          }

          if (isFirstMove){
            Serial.println("is first move");
          }else{
            Serial.println(" not first move");
          }
          Serial.println();
        }
      };

      struct PieceMove{//idk what else to do here lol
        int pieceId = -1;
        std::vector<Move> moves;

        PieceMove(int _pieceId, Move _move){
          pieceId = _pieceId;
          moves.push_back(_move);
        }

        PieceMove(int _pieceId, std::vector<Move> _move){
          pieceId = _pieceId;
          moves = _move;
        }
      };

      struct PieceRegistry{

        struct Entry{
          Point point;
          Piece piece;

          Entry(Point _point, Piece _piece){
            point = _point;
            piece = _piece;
          }

          Entry(){}

          bool operator==(const Entry& other) const{
            return (point == other.point) && (piece == other.piece);
          }
        };

        std::deque<Entry> reg;

        PieceRegistry(){
          reg.push_back(PieceRegistry::Entry(Point(1,1), Piece(Piece::KING, RED)));
          reg.push_back(PieceRegistry::Entry(Point(8,8), Piece(Piece::KING, BLUE)));
          reg.push_back(PieceRegistry::Entry(Point(1,8), Piece(Piece::ROOK, BLUE)));
          reg.push_back(PieceRegistry::Entry(Point(8,1), Piece(Piece::ROOK, RED)));
          /*reg.push_back(PieceRegistry::Entry(Point(1,1), Piece(Piece::ROOK, RED)));
          reg.push_back(PieceRegistry::Entry(Point(8,1), Piece(Piece::ROOK, RED)));

          reg.push_back(PieceRegistry::Entry(Point(1,2), Piece(Piece::PAWN, RED)));
          reg.push_back(PieceRegistry::Entry(Point(2,2), Piece(Piece::PAWN, RED)));
          reg.push_back(PieceRegistry::Entry(Point(3,2), Piece(Piece::PAWN, RED)));
          reg.push_back(PieceRegistry::Entry(Point(4,2), Piece(Piece::PAWN, RED)));
          reg.push_back(PieceRegistry::Entry(Point(5,2), Piece(Piece::PAWN, RED)));
          reg.push_back(PieceRegistry::Entry(Point(6,2), Piece(Piece::PAWN, RED)));
          reg.push_back(PieceRegistry::Entry(Point(7,2), Piece(Piece::PAWN, RED)));
          reg.push_back(PieceRegistry::Entry(Point(8,2), Piece(Piece::PAWN, RED)));
          
          reg.push_back(PieceRegistry::Entry(Point(2,1), Piece(Piece::KNIGHT, RED)));
          reg.push_back(PieceRegistry::Entry(Point(7,1), Piece(Piece::KNIGHT, RED)));
          reg.push_back(PieceRegistry::Entry(Point(3,1), Piece(Piece::BISHOP, RED)));
          reg.push_back(PieceRegistry::Entry(Point(6,1), Piece(Piece::BISHOP, RED)));
          reg.push_back(PieceRegistry::Entry(Point(5,1), Piece(Piece::QUEEN, RED)));
          reg.push_back(PieceRegistry::Entry(Point(1,7), Piece(Piece::PAWN, BLUE)));
          reg.push_back(PieceRegistry::Entry(Point(2,7), Piece(Piece::PAWN, BLUE)));
          reg.push_back(PieceRegistry::Entry(Point(3,7), Piece(Piece::PAWN, BLUE)));
          reg.push_back(PieceRegistry::Entry(Point(4,7), Piece(Piece::PAWN, BLUE)));
          reg.push_back(PieceRegistry::Entry(Point(5,7), Piece(Piece::PAWN, BLUE)));
          reg.push_back(PieceRegistry::Entry(Point(6,7), Piece(Piece::PAWN, BLUE)));
          reg.push_back(PieceRegistry::Entry(Point(7,7), Piece(Piece::PAWN, BLUE)));
          reg.push_back(PieceRegistry::Entry(Point(8,7), Piece(Piece::PAWN, BLUE)));      
          
          reg.push_back(PieceRegistry::Entry(Point(2,8), Piece(Piece::KNIGHT, BLUE)));
          reg.push_back(PieceRegistry::Entry(Point(7,8), Piece(Piece::KNIGHT, BLUE)));
          reg.push_back(PieceRegistry::Entry(Point(3,8), Piece(Piece::BISHOP, BLUE)));
          reg.push_back(PieceRegistry::Entry(Point(6,8), Piece(Piece::BISHOP, BLUE)));
          reg.push_back(PieceRegistry::Entry(Point(4,8), Piece(Piece::QUEEN, BLUE)));*/
        }

        void clearMoves(){
          for(int i = 0; i < reg.size(); i++){
            reg[i].piece.removePath();
          }
        }
      };

      enum GameState{
        awaitingPiecePickup,
        awaitingMoveCompletion,
        awaitingCapture,
        awaitingCastleCompletion
      };

      PieceRegistry pieceRegistry;
      Team currentTeam = RED;
      Team opponentTeam = BLUE;
      PieceRegistry::Entry& redKing = pieceRegistry.reg[0];
      PieceRegistry::Entry&  blueKing = pieceRegistry.reg[1];
      PieceRegistry::Entry& currentSideKing = redKing;
      GameState gameState = awaitingPiecePickup;
      GameState previousGameState;//goes to chess
      bGames::Chess::PieceRegistry::Entry* pieceRegEntryInPlay;//goes to chess
      bGames::Chess::PieceRegistry::Entry* castledPiece;//goes to chess
      bool inCheck = false;
      std::vector<int> piecesThreateningKing;
      std::vector<int> piecesBlockingCheckingPiece;
      std::vector<int> piecesThreatingCheckingPiece;

      Point getPiecePosition(int pieceIndex){//use this more
        return pieceRegistry.reg[pieceIndex].point;
      }

      int getPieceCount(){
        return pieceRegistry.reg.size();
      }

      int getPieceIndexAtPoint(Point point){
        int pieceIndex = -1;

        if(pieceRegistry.reg.size() > 0){

          for(int regIterator = 0; regIterator < pieceRegistry.reg.size(); regIterator++){

            if(point == pieceRegistry.reg[regIterator].point){
              pieceIndex = regIterator;
              break;
            }
          }
        }
        return pieceIndex;
      }

      bool ifOccupied(Point point){
          bool ifOccupied = false;

          int pieceIndex = - 1;

          pieceIndex = getPieceIndexAtPoint(point);

          if(pieceIndex >= 0){
            ifOccupied = true;
          }

        return ifOccupied;
      }

      bool ifPieceHasMoves(Point point){
        bool ifPieceHasMoves = false;

        int pieceIndex = getPieceIndexAtPoint(point);

        if(pieceIndex >= 0){

          if(pieceRegistry.reg[pieceIndex].piece.moves.size() > 0){        
            ifPieceHasMoves = true;
          }
        }  

        return ifPieceHasMoves;
      }

      void removeTakenPiece(Point point){

        int pieceIndex = getPieceIndexAtPoint(point);

        if(pieceIndex >= 0){
          pieceRegistry.reg.erase(pieceRegistry.reg.begin() + pieceIndex);
        }    
      }

      void changeTeam(){
        if(currentTeam == RED){
          currentTeam = BLUE;
          opponentTeam = RED;
          currentSideKing = redKing;
        }else if(currentTeam == BLUE){
          currentTeam = RED;
          opponentTeam = BLUE;
          currentSideKing = blueKing;
        }
      }

      Team getPieceTeam(Point point){

        Team pieceTeam = Team::NONE;

        int pieceIndex = getPieceIndexAtPoint(point);

        if(pieceIndex >= 0){
          pieceTeam = pieceRegistry.reg[pieceIndex].piece.team;
        }

        return pieceTeam;
      }

      Piece::Type getPieceType(Point point){

        Piece::Type pieceType = Piece::Type::NONE;

        int pieceIndex = getPieceIndexAtPoint(point);

        if(pieceIndex >= 0){
          pieceType = pieceRegistry.reg[pieceIndex].piece.type;
        }

        return pieceType;
      }

      bool isOccupiedByOpponent(Point point, Team team){

        Team pieceTeam = getPieceTeam(point);

        if(pieceTeam != team){
          return true;
        }else{
          return false;
        }
      }

      bool isOccupiedByOpponentKing(Point point){

        bool isOccupiedByOpponentKing = false;

        if(ifOccupied(point)){      

          if(isOccupiedByOpponent(point, opponentTeam)){

            Piece::Type occupyingPieceType = getPieceType(point);
        
            if(occupyingPieceType == Piece::KING){
              isOccupiedByOpponentKing = true;
            }
          }
        }
        return isOccupiedByOpponentKing;
      }

      PieceRegistry::Entry* getRegEntryAtPoint(Point point){

        int pieceIndex = getPieceIndexAtPoint(point);

        if(pieceIndex >= 0){
          return &pieceRegistry.reg[pieceIndex];
        }
      }
    
      std::vector<Move> getPathFromStraightLine(Point start, Point stop, Team team, bool isEndInclusive){
        std::vector<Point> testPoints = generateStraightLine(start, stop, isEndInclusive);
        std::vector<Move> moves;
        bool pathIsBlocked = false;

        for(int i = 0; i < testPoints.size(); i++){

          if(!pathIsBlocked){

            if(ifOccupied(testPoints[i])){

              pathIsBlocked = true;

              if(isOccupiedByOpponent(testPoints[i], team)){

                moves.push_back(Move(testPoints[i], Move::CONTESTED));
              }
            }else{
                moves.push_back(Move(testPoints[i], Move::UNCONTESTED));
            }
          }
        }
    
        return moves;
      }

      std::vector<Move> getPathFromDiagnalLine(Point start, int xMod, int yMod, Team team){
        std::vector<Point> testPoints = generateDiagnalLine(start, xMod, yMod);
        std::vector<Move> moves;
        int pointX = start.x;
        int pointY = start.y;
        bool isPathBlocked = false;
        bool pathIsValid = true;


        for(int i = 0; i < testPoints.size(); i++){

          if(!isPathBlocked){
            if(ifOccupied(testPoints[i])){

            isPathBlocked = true;

            if(isOccupiedByOpponent(testPoints[i], team)){
              moves.push_back(Move(testPoints[i], Move::CONTESTED));
            }
            }else{
              moves.push_back(Move(testPoints[i], Move::UNCONTESTED));
            }
          }
        }
    
        return moves;
      }

      std::vector<Move> generateStraightMoves(Team team, Point startingPoint){
        std::vector<Move> moves;

        std::vector<Move> posXMoves = getPathFromStraightLine(startingPoint, Point(8, startingPoint.y), team, true);

        if(posXMoves.size() > 0){
          moves.insert(moves.end(), posXMoves.begin(), posXMoves.end());
        }

        std::vector<Move> negXMoves = getPathFromStraightLine(startingPoint, Point(1, startingPoint.y), team, true);

        if(negXMoves.size() > 0){
          moves.insert(moves.end(), negXMoves.begin(), negXMoves.end());
        }

        std::vector<Move> posYMoves = getPathFromStraightLine(startingPoint, Point(startingPoint.x, 8), team, true);

        if(posYMoves.size() > 0){
          moves.insert(moves.end(), posYMoves.begin(), posYMoves.end());
        }

        std::vector<Move> negYMoves = getPathFromStraightLine(startingPoint, Point(startingPoint.x, 1), team, true);

        if(negYMoves.size() > 0){
          moves.insert(moves.end(), negYMoves.begin(), negYMoves.end());
        }

        return moves;
      }

      std::vector<Move> generateDiagnalMoves(Team team, Point startingPoint){
        std::vector<Move> moves;

        std::vector<Move> qOne = getPathFromDiagnalLine(startingPoint, 1, 1, team);

        if(qOne.size() > 0){
          moves.insert(moves.end(), qOne.begin(), qOne.end());
        }

        std::vector<Move> qTwo = getPathFromDiagnalLine(startingPoint, -1, 1, team);

        if(qTwo.size() > 0){
          moves.insert(moves.end(), qTwo.begin(), qTwo.end());
        }

        std::vector<Move> qThree = getPathFromDiagnalLine(startingPoint, -1, -1, team);

        if(qThree.size() > 0){
          moves.insert(moves.end(), qThree.begin(), qThree.end());
        }

        std::vector<Move> qFour = getPathFromDiagnalLine(startingPoint, 1, -1, team);

        if(qFour.size() > 0){
          moves.insert(moves.end(), qFour.begin(), qFour.end());
        }

        return moves;
      }

      std::vector<Move> getPawnMoves(Team team, Point point, bool isFirstMove){

        std::vector<Move> moves;
        int x = point.x;
        int y = point.y;

        std::vector<Point> testPoints;

        if(team == RED){
          testPoints.push_back(Point(x + 1, y + 1));
          testPoints.push_back(Point(x -1, y + 1));
          testPoints.push_back(Point(x, y + 1));
          testPoints.push_back(Point(x, y + 2));
        }else if(team == BLUE){
          testPoints.push_back(Point(x + 1, y - 1));
          testPoints.push_back(Point(x -1, y - 1));
          testPoints.push_back(Point(x, y - 1));
          testPoints.push_back(Point(x, y - 2));
        }

        int testPieceIndex = -1;

        for(int i = 0; i < 2; i++){

          if(ifOccupied(testPoints[i])){

            testPieceIndex = getPieceIndexAtPoint(testPoints[i]);

            if((pieceRegistry.reg[testPieceIndex].piece.team != currentTeam) && (testPoints[i].inBounds()) ){

              moves.push_back(Move(testPoints[i], Move::CONTESTED));
            }
          }
        }

        if((!ifOccupied(testPoints[2])) && (testPoints[2].inBounds())){

          moves.push_back(Move(testPoints[2], Move::UNCONTESTED));

          if((!ifOccupied(testPoints[3])) && (isFirstMove)){

            moves.push_back(Move(testPoints[3], Move::UNCONTESTED));  
          }
        }

        return moves;
      }

      std::vector<Move> getRookMoves(Team team, Point point){
        std::vector<Move> moves = generateStraightMoves(team, point);
        return moves;
      }

      std::vector<Move> getBishopMoves(Team team, Point point){
        std::vector<Move> moves = generateDiagnalMoves(team, point);

        return moves;
      }

      std::vector<Move> getQueenMoves(Team team, Point point){
        std::vector<Move> moves;

        std::vector<Move> straightMoves = generateStraightMoves(team, point);

        if(straightMoves.size() > 0){
          moves.insert(moves.end(), straightMoves.begin(), straightMoves.end());
        }

        std::vector<Move> diagnalMoves = generateDiagnalMoves(team, point);

        if(diagnalMoves.size() > 0){
          moves.insert(moves.end(), diagnalMoves.begin(), diagnalMoves.end());
        }

        return moves;
      }

      std::vector<Move> getKnightMoves(Team team, Point point){
        std::vector<Move> moves;
        int x = point.x;
        int y = point.y;

        std::vector<Point> testPoints;

        testPoints.push_back(Point(x + 1, y + 2));
        testPoints.push_back(Point(x + 2, y + 1));
        testPoints.push_back(Point(x + 1, y - 2));
        testPoints.push_back(Point(x + 2, y - 1));

        testPoints.push_back(Point(x - 1, y + 2));
        testPoints.push_back(Point(x - 2, y + 1));
        testPoints.push_back(Point(x - 1, y - 2));
        testPoints.push_back(Point(x - 2, y - 1));

        for(int i = 0; i < testPoints.size(); i++){

          if(testPoints[i].inBounds()){

            if(ifOccupied(testPoints[i])){

              if(isOccupiedByOpponent(testPoints[i], team)){
                moves.push_back(Move(testPoints[i], Move::CONTESTED));
              }
            }else{
              moves.push_back(Move(testPoints[i], Move::UNCONTESTED));
            }
          }
        }

        return moves;
      }

      std::vector<Move> getKingMoves(Team team, Point point){
        std::vector<Move> moves;
        int x = point.x;
        int y = point.y;

        std::vector<Point> testPoints;

        testPoints.push_back(Point(x,y + 1));
        testPoints.push_back(Point(x + 1,y + 1));
        testPoints.push_back(Point(x + 1,y));
        testPoints.push_back(Point(x + 1,y - 1));
        testPoints.push_back(Point(x,y - 1));
        testPoints.push_back(Point(x - 1,y - 1));
        testPoints.push_back(Point(x - 1,y));
        testPoints.push_back(Point(x - 1,y + 1));

        for(int i = 0; i < testPoints.size(); i++){

          if(testPoints[i].inBounds()){

            if(ifOccupied(testPoints[i])){

              if(isOccupiedByOpponent(testPoints[i], team)){
                moves.push_back(Move(testPoints[i], Move::CONTESTED));
              }
            }else{
              moves.push_back(Move(testPoints[i], Move::UNCONTESTED));
            }
          }
        }

        return moves;
      }

      void generateStandardPieceMoves(Team team){
        for(int i = 0; i < pieceRegistry.reg.size(); i++){

          Piece& piece = pieceRegistry.reg[i].piece;
          Point position = pieceRegistry.reg[i].point;

          if(piece.team == team){

            switch(piece.type){

              case Piece::PAWN:

                piece.moves = getPawnMoves(piece.team, position, piece.isFirstMove);

              break;

              case Piece::ROOK:

                piece.moves = getRookMoves(piece.team, position);

              break;

              case Piece::BISHOP:

                piece.moves = getBishopMoves(piece.team, position);

              break;

              case Piece::QUEEN:

                piece.moves = getQueenMoves(piece.team, position);
          
              break;

              case Piece::KNIGHT:

                piece.moves = getKnightMoves(piece.team, position);

              break;

              case Piece::KING:

              piece.moves = getKingMoves(piece.team, position);

              break;
            }
          }
        }
      }

      bool isDiagnalPiece(Piece::Type pieceType){
        if((pieceType == Piece::Type::BISHOP) || (pieceType == Piece::Type::QUEEN)){
          return true;
        }else{
          return false;
        }
      }

      bool isStraightPiece(Piece::Type pieceType){
        if((pieceType == Piece::Type::ROOK) || (pieceType == Piece::Type::QUEEN)){
          return true;
        }else{
          return false;
        }
      }

      void getStraightPinnedPath(std::vector<Point> path){

        bGames::Chess::PieceRegistry::Entry* blockingRegEntry;
        bGames::Chess::PieceRegistry::Entry* attackingRegEntry;
        int friendlyPieceCount = 0;

        for(int i = 0; i < path.size(); i++){

          if(ifOccupied(path[i])){

            if(!isOccupiedByOpponent(path[i], currentTeam)){

              friendlyPieceCount = friendlyPieceCount + 1;

              blockingRegEntry = getRegEntryAtPoint(path[i]);
            }

            if(isOccupiedByOpponent(path[i], currentTeam) && (friendlyPieceCount == 1)){

              bGames::Chess::Piece::Type pieceType = getPieceType(path[i]);

              if( isStraightPiece(pieceType)){

                attackingRegEntry = getRegEntryAtPoint(path[i]);

                std::vector<Move> newPath;

                for(int i = 0; i < path.size(); i++){

                  for(int j = 0; j < blockingRegEntry->piece.moves.size(); j++){

                    if(path[i] == blockingRegEntry->piece.moves[j].position){

                      newPath.push_back(blockingRegEntry->piece.moves[j]);
                    }
                  }
                }

                blockingRegEntry->piece.moves = newPath;
              }else{
                break;
              }
            }
          }
        }
      }

      void getDiagnalPinnedPath(std::vector<Point> path){

        bGames::Chess::PieceRegistry::Entry* blockingRegEntry;
        bGames::Chess::PieceRegistry::Entry* attackingRegEntry;
        int friendlyPieceCount = 0;

        for(int i = 0; i < path.size(); i++){

          if(ifOccupied(path[i])){

            if(!isOccupiedByOpponent(path[i], currentTeam)){

              friendlyPieceCount = friendlyPieceCount + 1;

              blockingRegEntry = getRegEntryAtPoint(path[i]);
            }

            if(isOccupiedByOpponent(path[i], currentTeam) && (friendlyPieceCount == 1)){

              bGames::Chess::Piece::Type pieceType = getPieceType(path[i]);

              if( isDiagnalPiece(pieceType)){

                attackingRegEntry = getRegEntryAtPoint(path[i]);

                std::vector<Move> newPath;

                for(int i = 0; i < path.size(); i++){

                  for(int j = 0; j < blockingRegEntry->piece.moves.size(); j++){

                    if(path[i] == blockingRegEntry->piece.moves[j].position){

                      newPath.push_back(blockingRegEntry->piece.moves[j]);
                    }
                  }
                }

                blockingRegEntry->piece.moves = newPath;
              }else{
                break;
              }
            }
          }
        }
      }

      void getPinMoves(){

        Point kingPos = currentSideKing.point;

        getStraightPinnedPath(generateStraightLine(kingPos, Point(kingPos.x,8), true));
        getStraightPinnedPath(generateStraightLine(kingPos, Point(kingPos.x,1), true));
        getStraightPinnedPath(generateStraightLine(kingPos, Point(8,kingPos.y), true));
        getStraightPinnedPath(generateStraightLine(kingPos, Point(1,kingPos.y), true));

        getDiagnalPinnedPath(generateDiagnalLine(kingPos, 1, 1));
        getDiagnalPinnedPath(generateDiagnalLine(kingPos, 1, -1));
        getDiagnalPinnedPath(generateDiagnalLine(kingPos, -1, 1));
        getDiagnalPinnedPath(generateDiagnalLine(kingPos, -1, -1));
      }

      void setCastle(PieceRegistry::Entry& king, PieceRegistry::Entry& rook){

        if(king.piece.isFirstMove && rook.piece.isFirstMove){
          bool pathIsClear = true;
          std::vector<Point> pointsBetweenPieces = generateStraightLine(king.point, rook.point, false);
          int pathSize = pointsBetweenPieces.size();
          

          for(int i = 0; i < pathSize; i++){//checks to see if path is clear between pieces

            if(ifOccupied(pointsBetweenPieces[i])){
              pathIsClear = false;
            }
          }

          if(pathIsClear){//add castle moves to each piece

            king.piece.moves.push_back(Move(rook.point, Move::CASTLE));
            rook.piece.moves.push_back(Move(king.point, Move::CASTLE));

            if(pathSize == 1){

              king.piece.moves.push_back(Move(Point(king.point.x + 2, king.point.x), Move::UNCONTESTED));
              rook.piece.moves.push_back(Move(Point(rook.point.x - 2, rook.point.x), Move::UNCONTESTED));
            }else{
              king.piece.moves.push_back(Move(Point(king.point.x - 2, king.point.x), Move::UNCONTESTED));
              rook.piece.moves.push_back(Move(Point(rook.point.x + 3, rook.point.x), Move::UNCONTESTED));
            }
          }
        }
      }

      void generateCastleMoves(){

        if(currentTeam == Team::RED){

          setCastle(redKing, pieceRegistry.reg[4]);

        }else if(currentTeam == Team::BLUE){

        }
      }

      //if piece paths intersect with point
      //get piece that intersects with point

      bool ifPathIntersectsWithPoint(std::vector<Move> moves, Point point){//use this everywhere lol
        bool ifIntersects = false;

        int moveCount = moves.size();

        for(int moveIterator = 0; moveIterator < moveCount; moveIterator++){

          if(moves[moveIterator].position == point){

            ifIntersects = true;
          }
        }

        return ifIntersects;
      }

      std::vector<int> getPiecesThatIntersectWithPoint(Point point){

        std::vector<int> pieces;

        int pieceRegistrySize = pieceRegistry.reg.size();

        if(pieceRegistrySize > 0){
          for(int regIterator = 0; regIterator < pieceRegistrySize; regIterator++){
            PieceRegistry::Entry regEntry = pieceRegistry.reg[regIterator];

            if(ifPathIntersectsWithPoint(regEntry.piece.moves, point)){
              pieces.push_back(regIterator);
            }
          }
        }

        return pieces;
      }

      std::vector<int> getPiecesThatIntersectWithPointByTeam(Team team, Point point){

        std::vector<int> pieceList;

        std::vector<int> oldPieceList = getPiecesThatIntersectWithPoint(point);

        int pieceCount = oldPieceList.size();

        for(int pieceIterator = 0; pieceIterator < pieceCount; pieceIterator++){

          if(pieceRegistry.reg[oldPieceList[pieceIterator]].piece.team == team){

            pieceList.push_back(pieceIterator);
          }
        }

        return pieceList;
      }

      void checkIfInCheck(){//modifies inCheck and piecesThreateningKing

        inCheck = false;
        piecesThreateningKing.clear();

        Point kingPos = currentSideKing.point;

        piecesThreateningKing = getPiecesThatIntersectWithPointByTeam(opponentTeam, kingPos);

        if(piecesThreateningKing.size() > 0){
          inCheck = true;
        }
      }

      /*

        Ways of getting out of check:
          moving king out of offending piece's path
          taking offending piece
          blocking offending piece
          

        after piece placed
        clear moves
        change team
        generate all piece moves

        check if any current piece paths intersect with opponent king position, if any do set piece to piecesThreateningKing and in check to true

        check if any pieces can take offending piece add them to piecesThreatingCheckingPiece add move to escapeCheckMoveList

        check if any pieces can block offending piece add them to piecesBlockingCheckingPiece add move to escapeCheckMoveList
        
        remove any opponent king moves that intersect with current piece moves if a king move does not intersect add move to escapeCheckMoveList

        clear all moves

        set moves to escapeCheckMoveList;
      */

      void generateMoves(Team team){
        generateStandardPieceMoves(team);

        //getPinMoves();

        //generateCastleMoves();
      }

      void movePieceToPoint(Point pieceCurrentPos, Point newPos){
        int pieceIndex = getPieceIndexAtPoint(pieceCurrentPos);

        if(pieceIndex >= 0){
          pieceRegistry.reg[pieceIndex].point = newPos;

          pieceRegistry.reg[pieceIndex].piece.isFirstMove = false;
        }
      }

      void changeGameState(GameState newGameState){//goes to chess

        previousGameState = gameState;

        gameState = newGameState;
      }

      bool awaitingPiecePickupRoutine(InputState change){//goes to interactable chess routine

      bool isValidSensorChange = false;

      bool isChangedPointOccupied = ifOccupied(change.point);

        if(isChangedPointOccupied && change.behavior == falling){

        if(ifPieceHasMoves(change.point)){

          changeGameState(awaitingMoveCompletion);

          pieceRegEntryInPlay = getRegEntryAtPoint(change.point);
          
          isValidSensorChange = true;

          //displayMoves(pieceRegEntryInPlay->piece.moves, leds);
          //display.addAnimation(pieceRegEntryInPlay->point, pieceRegEntryInPlay->piece.moves);
          //FastLED.show();

          Serial.println("proper piece picked up");

        }
      }
      return isValidSensorChange;
    }

      std::vector<Move> getKingMovesToEscapeCheck(){
        std::vector<Move> validMoves;

        if(piecesThreateningKing.size() == 0){

          int moveCount = currentSideKing.piece.moves.size();

          for(int moveIterator = 0; moveIterator < moveCount; moveIterator++){

            Point point = currentSideKing.piece.moves[moveIterator].position;

            int numOfPiecesContestingKingMove = getPiecesThatIntersectWithPointByTeam(opponentTeam, point).size();

            if(!numOfPiecesContestingKingMove < 0){

              validMoves.push_back(Move(point, Move::UNCONTESTED));
            }
          }
        }

        return validMoves;
      }

      std::vector<Move> getBlockableMoves(){

        std::vector<Move> moves;

        int pieceThreateningKingCount = piecesThreateningKing.size();

        bool pieceTypeHasStraightPath = false;
        bool pieceTypeHasDiagnalPath = false;

        if(pieceThreateningKingCount == 0){

          PieceRegistry::Entry regEntry =  pieceRegistry.reg[piecesThreateningKing[0]];

          Piece::Type pieceType = regEntry.piece.type;

          pieceTypeHasDiagnalPath = isDiagnalPiece(pieceType);
          pieceTypeHasStraightPath = isStraightPiece(pieceType);

          if(pieceTypeHasStraightPath || pieceTypeHasDiagnalPath){

            moves = getPathFromStraightLine(currentSideKing.point, regEntry.point, currentTeam, false);
          }
        }

        return moves;
      }

      void trimBlockingCheckMoves(){

        std::vector<Move> blockableMoves = getBlockableMoves();

        int blockableMoveCount = blockableMoves.size();

        int pieceCount = getPieceCount();

        for(int blockableMoveIterator = 0; blockableMoveIterator < blockableMoveCount; blockableMoveIterator++){

          for(int pieceIterator = 0; pieceIterator < pieceCount; pieceIterator++){

            PieceRegistry::Entry& piece = pieceRegistry.reg[pieceIterator];

            if(piece.piece.team == currentTeam){

              int pieceMoveSize = piece.piece.moves.size();

              for(int pieceMoveIterator = 0; pieceMoveIterator < pieceMoveSize; pieceMoveIterator++){

                bool validMove = false;

                std::vector<bGames::Chess::Move>& moves = piece.piece.moves;

                if(blockableMoves[blockableMoveIterator].position == moves[pieceMoveIterator].position){

                  validMove = true;
                }

                if(!validMove){
                  moves.erase(moves.begin() + pieceMoveIterator);
                }
              }
            }
          }
        }
      }

      void getMovesToEscapeCheck(){

        std::vector<Move> validKingMoves = getKingMovesToEscapeCheck();
        trimBlockingCheckMoves();
      }

      void completeTurnRoutine(){
      pieceRegEntryInPlay = NULL;      
      pieceRegistry.clearMoves();

      changeTeam();
      generateMoves(currentTeam);
      generateMoves(opponentTeam);

      checkIfInCheck();

      pieceRegistry.clearMoves();

      generateMoves(currentTeam);

      if(inCheck){
        getMovesToEscapeCheck();
      }
      
      changeGameState(awaitingPiecePickup);
    }

      bool awaitingCaptureRoutine(InputState change){//goes to interactable chess routine

      bool isInputValid = false;

      if((change.point == pieceRegEntryInPlay->point) && (change.behavior == rising)){

        isInputValid = true;

        completeTurnRoutine();
      }

      return isInputValid;
    }

      bool awaitingMoveCompletionRoutine(InputState change){//goes to interactable chess routine

      bool isInputValid = false;

      if(pieceRegEntryInPlay != NULL){

        for(int moveIndex = 0; moveIndex < pieceRegEntryInPlay->piece.moves.size(); moveIndex++){

          if((change.point == pieceRegEntryInPlay->piece.moves[moveIndex].position || change.point == pieceRegEntryInPlay->point)){

            isInputValid = true;

            if(change.point == pieceRegEntryInPlay->point){
              changeGameState(awaitingPiecePickup);
              //clearLeds(leds);
              //FastLED.show();

            }else if((pieceRegEntryInPlay->piece.moves[moveIndex].type == bGames::Chess::Move::UNCONTESTED)){
              movePieceToPoint(pieceRegEntryInPlay->point, change.point);
              completeTurnRoutine();
              break;
            }else if((pieceRegEntryInPlay->piece.moves[moveIndex].type == bGames::Chess::Move::CONTESTED)){
              
              changeGameState(awaitingCapture);
              removeTakenPiece(change.point);
              movePieceToPoint(pieceRegEntryInPlay->point, change.point);
              //clearLeds(leds);
              //setLedColor(change.point, CRGB::Green, leds);
              //FastLED.show();
              break;
            }else if((pieceRegEntryInPlay->piece.moves[moveIndex].type == bGames::Chess::Move::CASTLE)){
              castledPiece = getRegEntryAtPoint(change.point);
              movePieceToPoint(castledPiece->point, pieceRegEntryInPlay->point);
              movePieceToPoint(pieceRegEntryInPlay->point, change.point);
              changeGameState(awaitingCastleCompletion);
              //clearLeds(leds);
              //setLedColor(castledPiece->point, CRGB::Green, leds);
              //setLedColor(pieceRegEntryInPlay->point, CRGB::Green, leds);
              //FastLED.show();
              break;
            }
          }
        }
      }
      return isInputValid;
    }

      bool awaitingCastleCompletionRoutine(InputState change){//goes to interactable chess routine

        bool isInputValid = false;

        return isInputValid;
    }

      bool processInput(InputState change){//returns true or false if the input is valid

        bool isValidInput = false;

        switch(gameState){

          case awaitingPiecePickup:

            isValidInput = awaitingPiecePickupRoutine(change);

          break;

          case awaitingMoveCompletion:

            isValidInput = awaitingMoveCompletionRoutine(change);

          break;

          case awaitingCapture:

            isValidInput = awaitingCaptureRoutine(change);

          break;

          case awaitingCastleCompletion:

            isValidInput = awaitingCastleCompletionRoutine(change);

          break;
        }

        return isValidInput;
      }

      std::vector<Move> getCurrentPiecePath(){

        std::vector<Move> moves;

        if(pieceRegEntryInPlay != NULL){
          moves =  pieceRegEntryInPlay->piece.moves;
        }

        return moves;
      }

      GameState getGameState(){
        return gameState;
      }

      std::vector<Point> getPiecePositionByTeam(Team team){

        std::vector<Point> piecePos;

        if(pieceRegistry.reg.size() > 0){

          for(int i = 0; i < pieceRegistry.reg.size(); i++){

            if(pieceRegistry.reg[i].piece.team == team){

              piecePos.push_back(pieceRegistry.reg[i].point);
            }
          }
        }

        return piecePos;
      }
      };
};

class Display{
  public:

  struct Pixel{
    public:
    Point point;
    CRGB color;

    Pixel(Point _point, CRGB _color){

      point = _point;
      color = _color;
    }
  };

  struct Frame{
    public:
    std::vector<Pixel> pixelList;
  };

  struct Animation{
    public:
    std::vector<Frame> frameList;

    Animation(Point point, std::vector<bGames::Chess::Move> path){
      std::vector<std::vector<Point>> ring = generateConcentricRings(point);
      CRGB color;

      frameList.resize(ring.size());

      for(int i = 0; i < ring.size(); i++){

        for(int j = 0; j < ring[i].size(); j++){

          for(int k = 0; k < path.size(); k++){

            if(ring[i][j] == path[k].position){    
             
              switch(path[k].type){
                case bGames::Chess::Move::UNCONTESTED:
                  color = CRGB::Green;
                break;

                case bGames::Chess::Move::CONTESTED:
                  color = CRGB::Red;
                break;
              }

              frameList[i].pixelList.push_back(Pixel(path[k].position, color));
            }
          }
        }
      }
    }

    Animation(){
      Frame frame;

      for(int x = 0; x < 8; x++){
        for(int y = 0; y < 8; y++){
          frame.pixelList.push_back(Pixel(Point(x,y), CRGB::Black));
        }
      }

      frameList.push_back(frame);
    }
  };

  unsigned long animationDelay = 5;
  unsigned long previousMillis;
  int frameCounter = 0;
  std::deque<Animation> animation;
  bool isValid = false;

  void addAnimation(Point point, std::vector<bGames::Chess::Move> path){
    std::vector<std::vector<Point>> ring = generateConcentricRings(point);

    animation.push_back(Animation(point, path));

    isValid = true;
  }

  void displayFrame(int frameNum,  CRGB leds[64]){

    int pixelCount = animation[0].frameList[frameNum].pixelList.size();

    if(pixelCount > 0){

      for(int i = 0; i < pixelCount; i++){

        setLedColor(animation[0].frameList[frameNum].pixelList[i].point, animation[0].frameList[frameNum].pixelList[i].color, leds);
      }
    }
  }

  void clear(CRGB leds[64]){
    for(int i = 0; i < 64; i++){
      leds[i] = CRGB::Black;
    }
  }

  void run( CRGB leds[64], unsigned long currentMillis){
    if(((currentMillis - previousMillis) > animationDelay) && (isValid)){

      previousMillis = currentMillis;

      displayFrame(frameCounter, leds);
      FastLED.show();

      if(frameCounter == (animation[0].frameList.size() - 1)){
        isValid = false;
        animation.pop_back();
        frameCounter = 0;

      }else{

        frameCounter = frameCounter + 1;
      } 
    }
  }
};

void setPathToLeds(std::vector<bGames::Chess::Move> path, CRGB leds[64]){ //temporary until animated displays are working
  for(int i = 0; i < path.size(); i++){

    CRGB color;

    switch(path[i].type){
      case bGames::Chess::Move::Type::UNCONTESTED:
        color = CRGB::Green;
      break;

      case bGames::Chess::Move::Type::CONTESTED:
        color = CRGB::Red;
      break;
    }

    setLedColor(path[i].position, color, leds);
  }
}

enum SystemState{
  boardSetup,
  nominal,
  error
};

SystemState systemState = SystemState::boardSetup;
std::vector<InputState> sensorChange;
bGames::Chess::GameState gameState;
HallArray hallArray;
CRGB leds[64];
Display display;

void showPath(){
  std::vector<bGames::Chess::Move> moves = bGames::Chess::getCurrentPiecePath();

  clearDisplay(leds);

  if(moves.size() > 0){
    //display.clear(leds);
    //display.addAnimation(sensorChange[0].point, moves);
    
    setPathToLeds(moves, leds);
  }
  FastLED.show();
}

bool ifSquareIsOn(Point point){

  bool pieceIsSetup = false;

  if(hallArray.current[point.x - 1][point.y - 1] == 1){
    pieceIsSetup = true;
  }

  return pieceIsSetup;
}

void setupChessPiecesRoutine(){
  
  clearDisplay(leds);

  int piecesSetup = 0;

  std::vector<Point> redPos = bGames::Chess::getPiecePositionByTeam(bGames::Chess::Team::RED);
  std::vector<Point> bluePos = bGames::Chess::getPiecePositionByTeam(bGames::Chess::Team::BLUE);

  for(int i = 0; i < redPos.size(); i++){

    if(ifSquareIsOn(redPos[i])){
      piecesSetup++;
      setLedColor(redPos[i], CRGB::Black, leds);
    }else{
      setLedColor(redPos[i], CRGB::Red, leds);
    }
  }

  for(int i = 0; i < bluePos.size(); i++){

    if(ifSquareIsOn(bluePos[i])){
      piecesSetup++;
      setLedColor(bluePos[i], CRGB::Black, leds);
    }else{
      setLedColor(bluePos[i], CRGB::Blue, leds);
    }
  }

  FastLED.show();

  if(piecesSetup == (redPos.size() + bluePos.size())){
    systemState = SystemState::nominal;
  }
}

void chessRoutine(){
  if(bGames::Chess::processInput(sensorChange[0])){//if chess input is valid

    bGames::Chess::GameState gameState = bGames::Chess::getGameState();

    switch(gameState){

      case bGames::Chess::GameState::awaitingPiecePickup:
        clearDisplay(leds);
        FastLED.show();
      break;

      case bGames::Chess::GameState::awaitingMoveCompletion:
        showPath();
      break;

      case bGames::Chess::GameState::awaitingCapture:
        showPath();
      break;
    }
  }else{
    systemState = SystemState::error;
  }
}

void setup(){
  Serial.begin(115200);

  Serial.println("setup begin");
  Serial.println();

  //74HC595 pin setup
  pinMode(latch_clock, OUTPUT);
  pinMode(shift_clock, OUTPUT);
  pinMode(serial_data_Input_A, OUTPUT);
  pinMode(reset, OUTPUT);
  digitalWrite(reset, HIGH);

  //74HC165 pin setup
  pinMode(sh_ld, OUTPUT);
  pinMode(sh_inh, OUTPUT);
  digitalWrite(sh_inh, LOW);
  pinMode(clk, OUTPUT);
  pinMode(nQH, INPUT_PULLUP);

  FastLED.addLeds<NEOPIXEL, DATA_PIN>(leds, 64);
  FastLED.setBrightness(10);

  delay(150);

  clearDisplay(leds);
 
  FastLED.show();

  setupChessPiecesRoutine();

  Serial.println("Setup complete");
}

void loop(){
  sensorChange = hallArray.getInputChanges();

  if(sensorChange.size() > 0){

    switch(systemState){

      case SystemState::boardSetup:

        setupChessPiecesRoutine();

      break;

      case SystemState::nominal:

        chessRoutine();
        
      break;

      case SystemState::error:

      break;
    }

    sensorChange.clear();
  }
  //display.run(leds, millis());
}