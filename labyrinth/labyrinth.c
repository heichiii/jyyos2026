#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <assert.h>
#include <testkit.h>
#include "labyrinth.h"

#include <getopt.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>

extern char *optarg;
extern int optind, opterr, optopt;

struct option long_options[] = {
    {"map", required_argument, NULL, 'm'},
    {"player", required_argument, NULL, 'p'},
    {"move", required_argument, NULL, 'd'},
    {"version", no_argument, NULL, 'v'},
    {NULL, 0, NULL, 0}
};

void printUsage();
int main(int argc, char *argv[]) {
    // TODO: Implement this function

    Labyrinth labyrinth;
    memset(&labyrinth, 0, sizeof(Labyrinth)); // Initialize labyrinth structure

    int opt;
    char *mapFile=NULL;
    const char *direction = NULL;
    char playerId = '\0';
    while((opt = getopt_long(argc, argv, "m:p:v", long_options, NULL)) != -1) 
    {
        switch(opt) {
            case 'm':
                // Process map file
                size_t mapFileSize = strlen(optarg);
                mapFile = (char *)malloc(mapFileSize + 1);
                if (mapFile == NULL) {
                    fprintf(stderr, "Memory allocation failed for map file.\n");
                    exit(EXIT_FAILURE);
                }
                strncpy(mapFile, optarg, mapFileSize);
                mapFile[mapFileSize] = '\0'; // Null-terminate the string
                loadMap(&labyrinth, mapFile); // Call loadMap with the map file
                break;
            case 'p':
                // Process player ID
                playerId = optarg[0]; // Assuming player ID is a single character
                if (!isValidPlayer(playerId)) {
                    fprintf(stderr, "Invalid player ID: %c\n", playerId);
                    exit(EXIT_FAILURE);
                }
                break;
            case 'v':
                printf("%s\n", VERSION_INFO);
                break;
            case 'd':
                // Process move direction
                direction = optarg; // Assuming direction is a string
                // You can implement movePlayer function to handle the movement
                break;
            default:
                printUsage();
                exit(EXIT_FAILURE);
        }
    }
    if(playerId != '\0' && direction != NULL){
        if(!movePlayer(&labyrinth, playerId, direction)){
            fprintf(stderr, "Failed to move player %c in direction %s\n", playerId, direction);
            exit(EXIT_FAILURE);
        }
    }
    // movePlayer(&labyrinth, playerId, direction);
    saveMap(&labyrinth, mapFile);
    free(mapFile); // Free the allocated memory for mapFile

    return 0;
}

void printUsage() {
    printf("Usage:\n");
    printf("  labyrinth --map map.txt --player id\n");
    printf("  labyrinth -m map.txt -p id\n");
    printf("  labyrinth --map map.txt --player id --move direction\n");
    printf("  labyrinth --version\n");
}

bool isValidPlayer(char playerId) {
    // TODO: Implement this function
    int number=playerId - '0';
    if(number>=0 && number<=9){
        return true;
    }
    return false;
}

bool loadMap(Labyrinth *labyrinth, const char *filename) {
    // TODO: Implement this function
    int fd = open(filename, O_RDONLY);
    if (fd == -1) {
        perror("Error opening file");
        return false;
    }
    // TODO: Read the map file and populate the labyrinth structure
    char flag =1;
    for(int i=0;i<MAX_ROWS;i++){
        if(flag==0){
            break;
        }
        for(int j=0;j<MAX_COLS;j++){
            char c;
            ssize_t bytesRead = read(fd, &c, 1);
            if (bytesRead == -1) {
                perror("Error reading file");
                close(fd);
                return false;
            } else if (bytesRead == 0) {
                // End of file reached
                labyrinth->rows = i;
                flag = 0;
                labyrinth->map[i][j] = '\0'; // Null-terminate the row
                break;
            } else if (c == '\n') {
                labyrinth->cols = j;
                labyrinth->map[i][j] = '\0'; // Null-terminate the row
                break;
            }
            else {
                labyrinth->map[i][j] = c;
            }
        }
    }
    printf("Map loaded successfully. Rows: %d, Cols: %d\n", labyrinth->rows, labyrinth->cols);
    for(int i=0;i<labyrinth->rows;i++){
        printf("%s\n", labyrinth->map[i]);
    }
    close(fd);
    if(!isConnected(labyrinth)){
        fprintf(stderr, "Map is not connected.\n");
        return false;
    }
    return true;
}

Position findPlayer(Labyrinth *labyrinth, char playerId) {
    // TODO: Implement this function
    Position pos = {-1, -1};
    for(int i=0;i<labyrinth->rows;i++){
        for(int j=0;j<labyrinth->cols;j++){
            if(labyrinth->map[i][j]==playerId){
                pos.row=i;
                pos.col=j;
                return pos;
            }
        }
    }
    return pos;
}

Position findFirstEmptySpace(Labyrinth *labyrinth) {
    // TODO: Implement this function
    Position pos = {-1, -1};
    for(int i=0;i<labyrinth->rows;i++){
        for(int j=0;j<labyrinth->cols;j++){
            if(labyrinth->map[i][j]=='.'){
                pos.row=i;
                pos.col=j;
                return pos;
            }
        }
    }
    return pos;
}

bool isEmptySpace(Labyrinth *labyrinth, int row, int col) {
    // TODO: Implement this function
    if(row<0 || row>=labyrinth->rows || col<0 || col>=labyrinth->cols){
        return false;
    }
    if(labyrinth->map[row][col]=='.'){
        return true;
    }
    return false;
}

bool movePlayer(Labyrinth *labyrinth, char playerId, const char *direction) {
    // TODO: Implement this function
    Position playerPos = findPlayer(labyrinth, playerId);
    if(playerPos.row == -1 || playerPos.col == -1){
        playerPos = findFirstEmptySpace(labyrinth);
        if(playerPos.row == -1 || playerPos.col == -1){
            fprintf(stderr, "No empty space available to place the player.\n");
            return false;
        }
    }
    if(direction == NULL){
        fprintf(stderr, "Direction is NULL.\n");
        return false;
    }
    int newRow = playerPos.row;
    int newCol = playerPos.col;
    if(strcmp(direction, "up") == 0){
        newRow--;
    } else if(strcmp(direction, "down") == 0){
        newRow++;
    } else if(strcmp(direction, "left") == 0){
        newCol--;
    } else if(strcmp(direction, "right") == 0){
        newCol++;
    } else {
        fprintf(stderr, "Invalid direction: %s\n", direction);  
        return false;
    }
    if(newRow < 0 || newRow >= labyrinth->rows || newCol < 0 || newCol >= labyrinth->cols){
        fprintf(stderr, "New position is out of bounds.\n");
        return false;
    }
    if(labyrinth->map[newRow][newCol] != '.'){
        fprintf(stderr, "New position is not an empty space.\n");
        return false;
    }
    labyrinth->map[playerPos.row][playerPos.col] = '.';
    labyrinth->map[newRow][newCol] = playerId;
    return true;
}

bool saveMap(Labyrinth *labyrinth, const char *filename) {
    // TODO: Implement this function
    FILE *file = fopen(filename, "w");
    if (!file) {
        fprintf(stderr, "Failed to open file: %s\n", filename);
        return false;
    }
    for (int i = 0; i < labyrinth->rows; i++) {
        for (int j = 0; j < labyrinth->cols; j++) {
            fputc(labyrinth->map[i][j], file);
        }
        fputc('\n', file);
    }
    fclose(file);
    return true;
}

// Check if all empty spaces are connected using DFS
void dfs(Labyrinth *labyrinth, int row, int col, bool visited[MAX_ROWS][MAX_COLS]) {
    // TODO: Implement this function
    if (row < 0 || row >= labyrinth->rows || col < 0 || col >= labyrinth->cols) {
        return; // Out of bounds
    }
    if (labyrinth->map[row][col] != '.' || visited[row][col]) {
        return; // Not an empty space or already visited
    }
    visited[row][col] = true;
    dfs(labyrinth, row - 1, col, visited); // Up
    dfs(labyrinth, row + 1, col, visited); // Down
    dfs(labyrinth, row, col - 1, visited); // Left
    dfs(labyrinth, row, col + 1, visited); // Right
}

bool isConnected(Labyrinth *labyrinth) {
    // TODO: Implement this function
    Position start = findFirstEmptySpace(labyrinth);
    if (start.row == -1 || start.col == -1) {
        // No empty space found, consider it connected
        return true;
    }
    bool visited[MAX_ROWS][MAX_COLS];
    memset(visited, 0, sizeof(visited));
    dfs(labyrinth, start.row, start.col, visited);
    for(int i = 0; i < labyrinth->rows; i++) {
        for (int j = 0; j < labyrinth->cols; j++) {
            if (labyrinth->map[i][j] == '.' && !visited[i][j]) {
                return false; // Found an unvisited empty space
            }
        }
    }
    return true;
}
