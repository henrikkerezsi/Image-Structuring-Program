//----------------------------------------------------------------------------------------------------------------------
/// Assignment 4 - TU Graz, Introduction to Structured Programming
///
/// A simple terminal based image editing program, capable of loading, cropping and layering BMPs,
/// along with rendering the image to the terminal or into an output bmp file.
///
/// Author: Henrik Balint Kerezsi
//----------------------------------------------------------------------------------------------------------------------

// Memory ownership: caller frees, helpers only free temporary, not-returned mallocs
// EOF handling: treated as empty input

//Includes
#include <ctype.h>
#include "bmp.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

//Error codes and messages
#define EXIT_SUCCESS 0
#define MALLOC_FAILED_CODE 1
#define MALLOC_FAILED_ERROR "[ERROR] Memory allocation failed!\n"
#define INCORRECT_ARGUMENT_NUM_CODE 2
#define INCORRECT_ARGUMENT_NUM_ERROR "[ERROR] Invalid amount of command line parameters!\n"
#define WRONG_CANVAS_DIMENSION_CODE 3
#define WRONG_CANVAS_DIMENSION_ERROR "[ERROR] Invalid canvas size specified!\n"
#define COMMAND_UNKNOWN_ERROR "[ERROR] Command unknown!\n"
#define WRONG_COMMAND_ARGUMENT_COUNT "[ERROR] Wrong number of arguments!\n"
#define CANNOT_OPEN_FILE_ERROR "[ERROR] Cannot open file!\n"
#define FILE_OPEN_FAIL_CODE 10
#define INVALID_BMP_CODE 11
#define STRTOL_FAIL_CODE 12
#define WRONG_COMMAND_ARGUMENT_COUNT_CODE 13
#define NUMBER_OF_AVAILABLE_COMMANDS 11
#define INVALID_BMP_ERROR "[ERROR] Invalid file!\n"
#define BMP_ID_NOT_EXIST_ERROR "[ERROR] BMP ID not found!\n"
#define INVALID_CROP_COORDS "[ERROR] Crop coordinates are outside the BMP!\n"
#define INVALID_CROP_Y_COORDS "[ERROR] Crop coordinates do not form a valid rectangle!\n"
#define ALREADY_ROOT_LAYER_ERROR "[ERROR] Already at root layer!\n"
#define CANVAS_COORDS_OUT_OF_BOUNDS_ERROR "[ERROR] Canvas coordinates are invalid!\n"
#define INVALID_BLEND_MODE_ERROR "[ERROR] Invalid blend mode!\n"
#define BMP_NOT_FIT_CANVAS_ERROR "[ERROR] BMP does not fit on the canvas!\n"
#define LAYER_NOT_FOUND_ERROR "[ERROR] Layer ID not found!\n"
#define INVALID_FILE_PATH_ERROR "[ERROR] Invalid file path!\n"
#define DEFAULT_LAYER_COLOR 0xFFFFFFFF

typedef struct __attribute__((packed))
{
  uint16_t bitmap_signature_;// 'BM' = 0x4D42
  uint32_t file_size_bytes_;
  uint16_t reserved_field_one_;
  uint16_t reserved_field_two_;
  uint32_t pixel_data_offset_bytes_;
} bitmap_file_header;

typedef struct __attribute__((packed))
{
  uint32_t header_size_bytes_;
  int32_t image_width_pixels_;
  int32_t image_height_pixels_;
  uint16_t color_planes_count_;
  uint16_t bits_per_pixel_;
  uint32_t compression_method_;
  uint32_t pixel_data_size_bytes_;
  int32_t horizontal_resolution_pixels_per_meter_;
  int32_t vertical_resolution_pixels_per_meter_;
  uint32_t colors_used_count_;
  uint32_t important_colors_count_;
} bitmap_info_header;

typedef struct _BMP_
{
  int32_t width_;
  int32_t height_;
  uint32_t* pixels_;
} BMP;


typedef struct _CanvasLayer_
{
  size_t layer_id_;
  struct _CanvasLayer_* parent_;
  struct _CanvasLayer_** children_;
  size_t child_count_;
  int rendered_bmp_id_;
  int rendered_bmp_coordinates_x_;
  int rendered_bmp_coordinates_y_;
  char blend_mode_;
} Layer;

typedef enum
{
  INVALID,
  HELP,
  LOAD,
  CROP,
  PLACE,
  UNDO,
  PRINT,
  SWITCH,
  TREE,
  BMPS,
  SAVE,
  QUIT
} Command;

typedef struct
{
  const char* name_;
  Command command_;
} CommandEntry;

typedef struct _AppContext_
{
  const int width_;
  const int height_;

  const CommandEntry* commands_;

  BMP** bmp_library_;
  size_t bmp_library_size_;

  Layer* head_;
  Layer* active_layer_;
  int highest_layer_id_;

  int error_code_;
  bool running_;
} AppContext;



//----------------------------------------------------------------------------------------------------------------------
/// @brief Helper function, takes a given string and parses it into an entry of the Command enum
/// @param cmd String to parse into command
/// @param commands Array containing all available commands and the enum entries
/// @param command_count Count of commands in current enum
/// @return Enum entry for the command
Command parseCommand(const char* cmd, const CommandEntry* commands, const int command_count)
{
  for (int i = 0; i < command_count; i++)
  {
    if (strcmp(cmd, commands[i].name_) == 0) return commands[i].command_;
  }
  return INVALID;
}

//----------------------------------------------------------------------------------------------------------------------
/// @brief Helper function to tokenize a given string, with the delimiter " " (space)
/// @param array The string to parse
/// @param count_of_words Pointer to caller function's variable counting the amount of tokenized words after
/// processing.
/// @return Array of tokenized words without spaces (array of strings), original array not modified
char** split(const char* array, size_t* count_of_words)
{
  *count_of_words = 0;
  char* array_to_work_on = malloc((strlen(array) + 1) * sizeof(char));
  if (!array_to_work_on)
  {
    return NULL;
  }
  strcpy(array_to_work_on, array);
  size_t capacity = 8; //arbitrary value, expanded as needed later.

  char** split_array = malloc(capacity * sizeof(char*));
  if (!split_array)
  {
    free(array_to_work_on);
    return NULL;
  }

  char* word = strtok(array_to_work_on, " ");
  size_t i = 0;
  while (word != NULL)
  {
    if (*count_of_words >= capacity)
    {
      char** temp_split_array = realloc(split_array, capacity * 2 * sizeof(char*));
      if (!temp_split_array)
      {
        for (size_t k = 0; k < i; k++)
          free(split_array[k]);
        free(split_array);
        *count_of_words = 0;
        free(array_to_work_on);
        return NULL;
      }
      capacity *= 2;
      split_array = temp_split_array;
    }
    split_array[i] = malloc((strlen(word) + 1) * sizeof(char)); //allocate space for new word + null terminator
    if (!split_array[i])
    {
      for (size_t k = 0; k < i; k++)
        free(split_array[k]);
      free(split_array);
      *count_of_words = 0;
      free(array_to_work_on);
      return NULL;
    }
    strcpy(split_array[i], word);
    word = strtok(NULL, " ");
    i++;
    (*count_of_words)++;
  }
  free(array_to_work_on);
  if (*count_of_words == 0)
  {
    free(split_array);
    return NULL;
  }
  return split_array;
}

//----------------------------------------------------------------------------------------------------------------------
/// @brief Get arbitrary length user input, and store on heap.
/// @return Pointer to captured user input string on heap
char* getInput(void)
{
  size_t input_buffer_size = 16; //arbitrary value, expanded as needed later.
  char* input = malloc(input_buffer_size * sizeof(char));
  if (!input)
  {
    return NULL;
  }
  int character;
  while ((character = getchar()) == ' '); //ignore leading spaces

  size_t input_index = 0;
  input[input_index++] = (char)character; //write first character into array
  if (character != '\n' && character != EOF) //if input already empty, skip.
  {
    while ((character = getchar()) != '\n' && character != EOF) //continue reading until input ends
    {
      input[input_index] = character;
      if (input_index + 1 >= input_buffer_size)
      {
        char* temp_buffer = realloc(input, input_buffer_size * 2 * sizeof(char));
        if (!temp_buffer)
        {
          free(input);
          return NULL;
        }
        input = temp_buffer;
        input_buffer_size *= 2;
      }
      input_index++;
    }
  }
  if (character == EOF && input_index > 0)
    input[input_index - 1] = '\n'; // EOF treated as empty input

  // truncate to correct size input buffer
  input[input_index] = '\0';
  char* string = malloc((input_index + 1) * sizeof(char));
  if (!string)
  {
    free(input);
    return NULL;
  }
  strcpy(string, input);
  free(input);
  return string;
}

//----------------------------------------------------------------------------------------------------------------------
/// @brief Helper function to check if loaded BMP meets all criteria
/// a) Can be opened, b) File header can be read, c) Has BMP signature, d) can read info header
/// @param error_code Error code of a check
/// @param file_header File header of caller function to write to
/// @param info_header Info header of caller function to write to
/// @param bmp_file Opened BMP file to read from
void checkBMPForCorrectness(int* error_code, bitmap_file_header* file_header, bitmap_info_header* info_header,
  FILE* bmp_file)
{
  if (!bmp_file)
  {
    printf(CANNOT_OPEN_FILE_ERROR);
    *error_code = FILE_OPEN_FAIL_CODE;
    return;
  }
  if (fread(file_header, sizeof(*file_header), 1, bmp_file) != 1) //check if file can be opened
  {
    printf(CANNOT_OPEN_FILE_ERROR);
    *error_code = FILE_OPEN_FAIL_CODE;
    return;
  }

  if (file_header->bitmap_signature_ != 0x4D42) //check if file is a valid BMP
  {
    printf(INVALID_BMP_ERROR);
    *error_code = INVALID_BMP_CODE;
    return;
  }

  if (fread(info_header, sizeof(*info_header), 1, bmp_file) != 1)
  {
    printf(CANNOT_OPEN_FILE_ERROR);
    *error_code = FILE_OPEN_FAIL_CODE;
    return;
  }

  if (info_header->bits_per_pixel_ != 24 && info_header->bits_per_pixel_ != 32)
  { //Program only supports 24 and 32 bit/pixel BMPs
    printf(INVALID_BMP_ERROR);
    *error_code = INVALID_BMP_CODE;
    return;
  }
  *error_code = EXIT_SUCCESS; //file valid and read
}

//----------------------------------------------------------------------------------------------------------------------
/// @brief Helper function to read pixel data from a given BMP file row-by-row into a pixels array
/// @param error_code Caller function's variable to store potential error codes
/// @param pixels Array on heap to store read pixel data, i.e. actual image
/// @param file_header File header of BMP being read
/// @param info_header Info header of BMP being read
/// @param bmp_file Bmp file itself that is being read
void readPixelFromBMP(int* error_code, uint32_t* pixels, bitmap_file_header file_header, bitmap_info_header info_header,
  FILE* bmp_file)
{
  const int32_t width = info_header.image_width_pixels_;
  const int32_t bytesPerPixel = info_header.bits_per_pixel_ / 8;
  const int32_t raw_height = info_header.image_height_pixels_;
  const int32_t height = raw_height < 0 ? -raw_height : raw_height; //handle down-up BMP

  fseek(bmp_file, file_header.pixel_data_offset_bytes_, SEEK_SET);
  const int row_with_padding = (width * bytesPerPixel + 3) & ~3; //Pad row to 4-multiple bytes, to guarantee alignment
  uint8_t* row = malloc(row_with_padding);
  if (!row)
  {
    printf(MALLOC_FAILED_ERROR);
    *error_code = MALLOC_FAILED_CODE;
    return;
  }

  for (int32_t y = 0; y < height; y++)
  {
    if (fread(row, 1, row_with_padding, bmp_file) != (size_t)row_with_padding) //Is corrupt if not expected size
    {
      printf(CANNOT_OPEN_FILE_ERROR);
      *error_code = FILE_OPEN_FAIL_CODE;
      free(row);
      return;
    }

    const uint8_t* next_row_pointer = row; //moving pointer
    for (int32_t x = 0; x < width; x++)
    {
      const uint8_t blue = next_row_pointer[0];
      const uint8_t green = next_row_pointer[1];
      const uint8_t red = next_row_pointer[2];
      const uint8_t alpha = (bytesPerPixel == 4) ? next_row_pointer[3] : 255; //If no alpha channel, treat as max alpha
      const int top_down_y = (raw_height > 0) ? (height - 1 - y) : y; // Flip BMP to start with top row in memory
      pixels[top_down_y * width + x] = (alpha<<24)|(red<<16)|(green<<8)|blue;
      next_row_pointer += bytesPerPixel; //Move pointer to beginning of next pixel chunk
    }
  }

  free(row);
  *error_code = EXIT_SUCCESS;
}

//----------------------------------------------------------------------------------------------------------------------
///@brief Load BMP file from specified path, then store it in memory (heap)
///@param path Path to target bmp
///@param bmp_library Bmp library array
///@param bmp_library_size Pointer to size_t denoting the amount of BMPs in the library
///@param error_code Pointer to variable used to return error codes to caller function, for later handling
///@return Pointer to updated bmp library list
BMP** loadBMP(const char* path, BMP** bmp_library, size_t* bmp_library_size, int* error_code)
{
  bitmap_file_header file_header;
  bitmap_info_header info_header;
  FILE* bmp_file = fopen(path, "rb");

  checkBMPForCorrectness(error_code, &file_header, &info_header, bmp_file);
  if (*error_code != EXIT_SUCCESS)
  {
    if (bmp_file)
      fclose(bmp_file);
    return bmp_library;
  }

  const int32_t width = info_header.image_width_pixels_;
  const int32_t raw_height = info_header.image_height_pixels_;
  const int32_t height = raw_height < 0 ? -raw_height : raw_height; //handle down-up BMP

  uint32_t* pixels = malloc((size_t)width * height * sizeof(uint32_t));
  if (!pixels)
  {
    printf(MALLOC_FAILED_ERROR);
    *error_code = MALLOC_FAILED_CODE;
    fclose(bmp_file);
    return bmp_library;
  }

  readPixelFromBMP(error_code, pixels, file_header, info_header, bmp_file);
  if (*error_code != EXIT_SUCCESS)
  {
    free(pixels);
    fclose(bmp_file);
    return bmp_library;
  }
  fclose(bmp_file);

  //Allocate space for new, larger BMP library
  BMP** temp = realloc(bmp_library, (*bmp_library_size + 1) * sizeof(BMP*));
  if (!temp)
  {
    printf(MALLOC_FAILED_ERROR);
    *error_code = MALLOC_FAILED_CODE;
    free(pixels);
    return bmp_library;
  }
  bmp_library = temp;

  //Allocate space for new BMP
  BMP* bmp = malloc(sizeof(BMP));
  if (!bmp)
  {
    printf(MALLOC_FAILED_ERROR);
    *error_code = MALLOC_FAILED_CODE;
    free(pixels);
    return bmp_library;
  }

  bmp->width_ = width;
  bmp->height_ = height;
  bmp->pixels_ = pixels;

  bmp_library[*bmp_library_size] = bmp; //Add BMP to library
  (*bmp_library_size)++;

  printf("Loaded %s with ID %zu and dimensions %d %d\n", path, *bmp_library_size - 1, width, height);

  *error_code = EXIT_SUCCESS;
  return bmp_library;
}

//----------------------------------------------------------------------------------------------------------------------
/// @brief Helper function to convert a given string into a long, utilizing strtol, and the ability to easily handle
/// conversion fails.
/// @param string Input string to parse
/// @param error_code Pointer to caller function's int variable to store error codes of conversion
/// @return Converted long value
long toLong(const char* string, int* error_code)
{
  char* end;
  const long result = strtol(string, &end, 10);
  if (*end != '\0')
  {
    *error_code = STRTOL_FAIL_CODE;
    return 0;
  }
  *error_code = EXIT_SUCCESS;
  return result;
}

//----------------------------------------------------------------------------------------------------------------------
/// @brief Helper function to validate coordinates for function cropBMP()
/// @param strtol_error_code Array of error codes from strtol
/// @param error_code Pointer to caller function's int to store error code of function
/// @param bmp_id ID of BMP currently being cropped
/// @param coordinates Packed array of user supplied coordinates after strtol processing
/// @param bmp_library Library of all available BMPs loaded into program
/// @param bmp_library_size Current size of BMP library
void checkCoordinateValidity(const int strtol_error_code[5], int* error_code, const long bmp_id,
  const long coordinates[4], BMP** bmp_library, const size_t bmp_library_size)
{
  const long user_x1 = coordinates[0];
  const long user_y1 = coordinates[1];
  const long user_x2 = coordinates[2];
  const long user_y2 = coordinates[3];
  for (size_t i = 0; i < 5; i++) //Check if any conversions failed, i.e. user didn't input a number
  {
    if (strtol_error_code[i] != EXIT_SUCCESS)
    {
      *error_code = STRTOL_FAIL_CODE;
      printf(INVALID_CROP_COORDS);
      return;
    }
  }
  if (bmp_id < 0 || bmp_id > (int)(bmp_library_size - 1))
  {
    printf(BMP_ID_NOT_EXIST_ERROR);
    *error_code = INVALID_BMP_CODE;
    return;
  }
  const int width = bmp_library[bmp_id]->width_;
  const int height = bmp_library[bmp_id]->height_;
  if (user_x1 < 1 || user_y1 < 1 || user_x2 < 1 || user_y2 < 1)
  {
    printf(INVALID_CROP_COORDS);
    *error_code = INVALID_BMP_CODE;
    return;
  }
  if (user_x1 > width || user_x2 > width || user_y1 > height || user_y2 > height)
  {
    printf(INVALID_CROP_COORDS);
    *error_code = INVALID_BMP_CODE;
    return;
  }
  if (user_x1 > user_x2 || user_y1 > user_y2)
  {
    printf(INVALID_CROP_COORDS);
    *error_code = INVALID_BMP_CODE;
    return;
  }
  *error_code = EXIT_SUCCESS;
}

//----------------------------------------------------------------------------------------------------------------------
///@brief Function used to crop an existing (already loaded) BMP to specified size
///@param bmp_library BMP library array
///@param bmp_library_size Pointer to size_t denoting the count of BMPs in library
///@param tokenized_command Command input by user, already tokenized by split() function
///@param error_code Pointer to integer used to return error codes to caller function
///@return Pointer to updated BMP library array
BMP** cropBMP(BMP** bmp_library, size_t* bmp_library_size, char** tokenized_command, int* error_code)
{
  // Convert user input string into numbers
  int strtol_error_code[5] = {EXIT_SUCCESS}; //initialize array for handling error codes for conversion
  const long user_x1 = toLong(tokenized_command[2], &strtol_error_code[0]);
  const long user_y1 = toLong(tokenized_command[3], &strtol_error_code[1]);
  const long user_x2 = toLong(tokenized_command[4], &strtol_error_code[2]);
  const long user_y2 = toLong(tokenized_command[5], &strtol_error_code[3]);
  const long bmp_id = toLong(tokenized_command[1], &strtol_error_code[4]);

  const long coordinates[4] = {user_x1, user_y1, user_x2, user_y2}; //pack coordinates into array
  checkCoordinateValidity(strtol_error_code, error_code, bmp_id, coordinates, bmp_library, *bmp_library_size);
  if (*error_code != EXIT_SUCCESS)
    return bmp_library;

  const int width = bmp_library[bmp_id]->width_;

  BMP* bmp = malloc(sizeof(BMP));
  if (!bmp)
  {
    printf(MALLOC_FAILED_ERROR);
    *error_code = MALLOC_FAILED_CODE;
    return bmp_library;
  }

  const long internal_x1 = user_x1 - 1;
  const long internal_y1 = user_y1 - 1;
  bmp->width_ = (int) user_x2 - internal_x1;
  bmp->height_ = (int) user_y2 - internal_y1;

  uint32_t* pixel_array = malloc(bmp->width_ * bmp->height_ * sizeof(uint32_t));
  if (!pixel_array)
  {
    free(bmp);
    printf(MALLOC_FAILED_ERROR);
    *error_code = MALLOC_FAILED_CODE;
    return bmp_library;
  }
  for (int i = 0; i < bmp->height_; i++)
  {
    for (int x = 0; x < bmp->width_; x++)
    {
      const long current_y = internal_y1 + i;
      const long current_x = internal_x1 + x;
      pixel_array[i * bmp->width_ + x] = bmp_library[bmp_id]->pixels_[current_y * width + current_x];
    }
  }

  bmp->pixels_ = pixel_array;
  BMP** temp = realloc(bmp_library, (*bmp_library_size + 1) * sizeof(BMP*));
  if (!temp)
  {
    free(bmp);
    free(pixel_array);
    printf(MALLOC_FAILED_ERROR);
    *error_code = MALLOC_FAILED_CODE;
    return bmp_library;
  }

  bmp_library = temp;
  bmp_library[*bmp_library_size] = bmp;
  (*bmp_library_size)++;
  printf("Cropped ID %lu to new ID %lu with dimensions %d x %d\n",
    bmp_id, (*bmp_library_size)-1, bmp->width_, bmp->height_);
  return bmp_library;
}

//----------------------------------------------------------------------------------------------------------------------
/// @brief Helper function to validate data needed to place a BMP on the canvas
/// @param tokenized_command Array of words containing the command tokens entered by the user
/// @param width Canvas width
/// @param height Canvas height
/// @param bmp_library_size Count of BMPs in the current library
/// @param bmp_library BMP library itself, containing every loaded BMP
/// @return exit code of check
int validateBMPplace(char** tokenized_command, const int width, const int height,
  const size_t bmp_library_size, BMP** bmp_library)
{
  int strtol_error_code[3] = {EXIT_SUCCESS};
  const long bmp_id = toLong(tokenized_command[1], &strtol_error_code[0]);
  const long place_x_coordinate = toLong(tokenized_command[2], &strtol_error_code[1]) - 1;
  const long place_y_coordinate = toLong(tokenized_command[3], &strtol_error_code[2]) - 1;
  for (size_t i = 0; i < 3; i++)
  {
    if (strtol_error_code[i] != EXIT_SUCCESS)
    {
      printf(CANVAS_COORDS_OUT_OF_BOUNDS_ERROR);
      return WRONG_CANVAS_DIMENSION_CODE;
    }
  }
  if ((size_t) bmp_id >= bmp_library_size)
  {
    printf(BMP_ID_NOT_EXIST_ERROR);
    return INVALID_BMP_CODE;
  }
  if (place_x_coordinate >= width || place_x_coordinate < 0 || place_y_coordinate >= height || place_y_coordinate < 0)
  {
    printf(CANVAS_COORDS_OUT_OF_BOUNDS_ERROR);
    return WRONG_CANVAS_DIMENSION_CODE;
  }
  if (bmp_library[bmp_id]->width_ + place_x_coordinate > width ||
    bmp_library[bmp_id]->height_ + place_y_coordinate > height)
  {
    printf(BMP_NOT_FIT_CANVAS_ERROR);
    return WRONG_CANVAS_DIMENSION_CODE;
  }
  if (strcmp(tokenized_command[4], "n") != 0 && strcmp(tokenized_command[4], "m") != 0 &&
    strcmp(tokenized_command[4], "s") != 0)
  {
    printf(INVALID_BLEND_MODE_ERROR);
    return WRONG_CANVAS_DIMENSION_CODE;
  }
  return EXIT_SUCCESS;
}

//----------------------------------------------------------------------------------------------------------------------
///@brief Function to place a given BMP on a new canvas layer at specified coordinates and blend mode
///@param active_layer Pointer to currently active layer in the layer tree
///@param tokenized_command Tokenized command entered by user
///@param highest_layer_id The currently highest layer ID in the layer tree
///@param error_code Pointer to error code variable of caller function (used to return MALLOC_FAILED)
void placeBMP(Layer** active_layer, char** tokenized_command, int* highest_layer_id, int* error_code)
{
  const size_t new_layer_id = (*highest_layer_id) + 1;
  int strtol_error_code; //Validity checks ignored, since they have already been done before
  const int bmp_id = (int)toLong(tokenized_command[1], &strtol_error_code);
  const int x = (int)toLong(tokenized_command[2], &strtol_error_code) - 1;
  const int y = (int)toLong(tokenized_command[3], &strtol_error_code) - 1;
  const char blend_mode = *tokenized_command[4];

  Layer* new_layer = malloc(sizeof(Layer));
  if (!new_layer)
  {
    *error_code = MALLOC_FAILED_CODE;
    return;
  }

  new_layer->rendered_bmp_id_ = bmp_id;
  new_layer->rendered_bmp_coordinates_x_ = x;
  new_layer->rendered_bmp_coordinates_y_ = y;
  new_layer->blend_mode_ = blend_mode;
  new_layer->layer_id_ = new_layer_id;
  new_layer->children_ = NULL;
  new_layer->child_count_ = 0;
  new_layer->parent_ = *active_layer;

  Layer** temp_child_array = realloc((*active_layer)->children_,
    ((*active_layer)->child_count_ + 1) * sizeof(Layer*));
  if (!temp_child_array)
  {
    free(new_layer);
    *error_code = MALLOC_FAILED_CODE;
    return;
  }

  (*active_layer)->children_ = temp_child_array;
  (*active_layer)->children_[(*active_layer)->child_count_] = new_layer;
  (*active_layer)->child_count_ += 1;
  *highest_layer_id += 1;
  *active_layer = new_layer;

  printf("Switched to layer %lu\n", new_layer_id);
  *error_code = EXIT_SUCCESS;
}

//----------------------------------------------------------------------------------------------------------------------
///@brief Helper function to blend individual pixel color channels according to blend mode
///@param bottom_pixel Integer value of pixel to blend on top of
///@param top_pixel Integer value to blend on to bottom pixel
///@param blend_mode Character indicating this pixel's blend mode
uint32_t blendPixels(const uint32_t bottom_pixel, const uint32_t top_pixel, const char blend_mode)
{
  // Extract components
  const uint8_t bottom_red = (bottom_pixel >> 16) & 0xFF;
  const uint8_t bottom_green = (bottom_pixel >> 8) & 0xFF;
  const uint8_t bottom_blue = bottom_pixel & 0xFF;

  const uint8_t top_red = (top_pixel >> 16) & 0xFF;
  const uint8_t top_green = (top_pixel >> 8) & 0xFF;
  const uint8_t top_blue = top_pixel & 0xFF;
  const uint8_t top_alpha = (top_pixel >> 24) & 0xFF;

  double final_red;
  double final_green;
  double final_blue;

  switch (blend_mode)
  {
    case 'n': // normal
    {
      const double alpha = top_alpha / 255.0;
      final_red = alpha * top_red + (1.0 - alpha) * bottom_red;
      final_green = alpha * top_green + (1.0 - alpha) * bottom_green;
      final_blue = alpha * top_blue + (1.0 - alpha) * bottom_blue;
      break;
    }
    case 'm': // multiply
    {
      final_red = (bottom_red * top_red) / 255.0;
      final_green = (bottom_green * top_green) / 255.0;
      final_blue = (bottom_blue * top_blue) / 255.0;
      break;
    }
    case 's': // subtract
    {
      final_red = (bottom_red > top_red ? bottom_red - top_red : top_red - bottom_red);
      final_green = (bottom_green > top_green ? bottom_green - top_green : top_green - bottom_green);
      final_blue = (bottom_blue > top_blue ? bottom_blue - top_blue : top_blue - bottom_blue);
      break;
    }
    default:
    {
      final_red = top_red;
      final_green = top_green;
      final_blue = top_blue;
      break;
    }
  }

  // Clamp and convert to uint8_t at the very end
  const uint8_t out_r = (uint8_t)(final_red < 0 ? 0 : (final_red > 255 ? 255 : final_red));
  const uint8_t out_g = (uint8_t)(final_green < 0 ? 0 : (final_green > 255 ? 255 : final_green));
  const uint8_t out_b = (uint8_t)(final_blue < 0 ? 0 : (final_blue > 255 ? 255 : final_blue));

  // Output alpha is always 255
  return (255 << 24) | (out_r << 16) | (out_g << 8) | out_b;
}

//----------------------------------------------------------------------------------------------------------------------
///@brief Function used to render canvas, from root node to currently active one, into a final BMP image
///@param layer_chain Chain of layers going from root layer to currently active one, to render
///@param chain_length Count of layers in chain
///@param context Pointer to appcontext struct
///@return Rendered canvas, as a uint32_t array of pixels
uint32_t* renderCanvas(Layer** layer_chain, const size_t chain_length, AppContext* context)
{
  const int width = context->width_;
  const int height = context->height_;
  uint32_t* canvas = malloc(width * height * sizeof(uint32_t));
  if (!canvas)
  {
    context->error_code_ = MALLOC_FAILED_CODE;
    return NULL;
  }
  for (int i = 0; i < height * width; i++)
    canvas[i] = DEFAULT_LAYER_COLOR;
  for (size_t i = 0; i < chain_length; i++)
  {
    const Layer* layer = layer_chain[i];
    if (layer->parent_ == NULL)
      continue; //is root layer
    const BMP* bmp = context->bmp_library_[layer->rendered_bmp_id_];
    const int offset_x = layer->rendered_bmp_coordinates_x_;
    const int offset_y = layer->rendered_bmp_coordinates_y_;
    const char blend_mode = layer->blend_mode_;

    for (int y = 0; y < bmp->height_; y++)
    {
      for (int x = 0; x < bmp->width_; x++)
      {
        const int canvas_x = x + offset_x;
        const int canvas_y = y + offset_y;
        if (canvas_x < 0 || canvas_x >= width || canvas_y < 0 || canvas_y >= height)
          continue;
        const uint32_t top_pixel = bmp->pixels_[y * bmp->width_ + x];
        uint32_t* canvas_pixel = &canvas[canvas_y * width + canvas_x];

        *canvas_pixel = blendPixels(*canvas_pixel, top_pixel, blend_mode);
      }
    }
  }
  context->error_code_ = EXIT_SUCCESS;
  return canvas;
}

//----------------------------------------------------------------------------------------------------------------------
///@brief Helper function used to print the header of the canvas, numbering each column
///@param width Width of the canvas
void printCanvasHeader(const int width)
{
  printf("   ");
  for (int x = 0; x < width; x++)
    printf(" %02d", x + 1);
  printf("\n");
}

//----------------------------------------------------------------------------------------------------------------------
///@brief Helper function used to print the footer of the canvas, the ---- lines
///@param width Width of the canvas
void printCanvasFooter(const int width)
{
  printf("  ");
  for (int x = 0; x < width * 3 + 2; x++)
    printf("-");
  printf("\n");
}

//----------------------------------------------------------------------------------------------------------------------
///@brief Helper function to print a row of the canvas containing only the default layer color
///@param y Counter of caller function indicating the y coordinates of the current row of the image
///@param width Width of the canvas
void printDefaultColorRow(const int y, const int width)
{
  printf("%02d|", y + 1);
  for (int x = 0; x < width; x++)
  {
    const uint8_t red = DEFAULT_LAYER_COLOR >> 16 & 0xFF;
    const uint8_t green = DEFAULT_LAYER_COLOR >> 8 & 0xFF;
    const uint8_t blue = DEFAULT_LAYER_COLOR & 0xFF;
    printf("\x1b[38;2;%d;%d;%dm███\x1b[0m", red, green, blue);
  }
  printf("|\n");
}

//----------------------------------------------------------------------------------------------------------------------
///@brief Helper function used to print an entire row of the canvas, used for rendered (i.e. non default) canvases
///@param y Counter of caller function indicating the y row of the image
///@param width Width of the canvas
///@param canvas Pointer to the canvas array of integers
void printCanvasRow(const int y, const int width, const uint32_t* canvas)
{
  printf("%02d|", y + 1);
  for (int x = 0; x < width; x++)
  {
    const uint32_t pixel = canvas[y * width + x];

    const uint8_t red = pixel >> 16 & 0xFF;
    const uint8_t green = pixel >> 8 & 0xFF;
    const uint8_t blue = pixel & 0xFF;
    printf("\x1b[38;2;%d;%d;%dm███\x1b[0m", red, green, blue);
  }
  printf("|\n");
}


//----------------------------------------------------------------------------------------------------------------------
///@brief Function to print rendered canvas onto the terminal
///@param command_token_count Count of tokens command was called with
///@param context Pointer to app context struct
void printCanvas(const size_t command_token_count, AppContext* context)
{
  if (command_token_count != 1)
  {
    printf(WRONG_COMMAND_ARGUMENT_COUNT);
    return;
  }

  const int width = context->width_;
  const int height = context->height_;

  if (context->active_layer_->parent_ == NULL)// If the active layer is root, canvas is purely white
  {
    printCanvasHeader(width);
    for (int y = 0; y < height; y++)
    {
      printDefaultColorRow(y, width);
    }
    printCanvasFooter(width);
    return;
  }

  size_t chain_size = 0;
  for (Layer* n = context->active_layer_; n; n = n->parent_)
    chain_size++; //If n->parent_ is null, condition "n" will be false, i.e. top reached
  Layer** render_chain = malloc(chain_size * sizeof(Layer*));
  if (!render_chain)
  {
    context->error_code_ = MALLOC_FAILED_CODE;
    return;
  }

  Layer* node = context->active_layer_;
  for (size_t i = chain_size; i-- > 0; )
  {
    render_chain[i] = node;
    node = node->parent_;
  }

  uint32_t* canvas = renderCanvas(render_chain, chain_size, context);
  if (context->error_code_ == MALLOC_FAILED_CODE)
  {
    free(render_chain);
    return; //error code already set correctly
  }

  printCanvasHeader(width);
  for (int y = 0; y < height; y++)
  {
    printCanvasRow(y, width, canvas);
  }
  printCanvasFooter(width);

  free(canvas);
  free(render_chain);
  context->error_code_ = EXIT_SUCCESS;
}

//----------------------------------------------------------------------------------------------------------------------
///@brief Function to print a visual representation of the currently loaded BMPs
///@param command_token_count Count of command tokens the user called the function with
///@param bmp_library Library of currently loaded BMPs
///@param bmp_library_size Count of BMPs in library
void printBMPLibrary(const size_t command_token_count, BMP** bmp_library, const size_t bmp_library_size)
{
  if (command_token_count != 1)
  {
    printf(WRONG_COMMAND_ARGUMENT_COUNT);
    return;
  }
  if (!bmp_library)
    return;
  for (size_t i = 0; i < bmp_library_size; i++)
  {
    if (bmp_library[i])
      printf("BMP %lu has dimensions %d x %d\n", i, bmp_library[i]->width_, bmp_library[i]->height_);
  }
}

//----------------------------------------------------------------------------------------------------------------------
///@brief Helper function to free array of tokenized commands (generated by split() function)
///@param array Array of words to free
///@param count Count of words in array
void freeSplit(char** array, const size_t count) {
  if (!array)
    return;
  for (size_t i = 0; i < count; i++)
    free(array[i]);
  free(array);
}

//----------------------------------------------------------------------------------------------------------------------
///@brief Helper function used to free library of BMPs loaded into memory
///@param library Library of BMPs currently loaded into memory
///@param bmp_library_size Count of BMPs in library
void freeBMPLibrary(BMP** library, const size_t bmp_library_size)
{
  if (!library)
    return;
  for (size_t i = 0; i < bmp_library_size; i++)
  {
    if (!library[i])
      continue;
    free(library[i]->pixels_);
    free(library[i]);
  }
  free(library);
}

//----------------------------------------------------------------------------------------------------------------------
///@brief Function to print tree of canvas layers in the program, called recursively
///@param node Current node to print
///@param depth Depth of current node in the tree
void printLayerTree(Layer* node, const size_t depth)
{
  if (!node)
    return;
  for (size_t i = 0; i < depth; i++)
    printf("   ");
  if (node->layer_id_ == 0)
    printf("Layer %lu\n", node->layer_id_);
  else
    printf("Layer %lu renders BMP %d at %d %d\n", node->layer_id_, node->rendered_bmp_id_,
      node->rendered_bmp_coordinates_x_ + 1, node->rendered_bmp_coordinates_y_ + 1);

  for (size_t i = 0; i < node->child_count_; i++)
  {
    printLayerTree(node->children_[i], depth + 1);
  }
}

//----------------------------------------------------------------------------------------------------------------------
///@brief Helper function to find a target layer in the tree of canvas layers, by layer ID, recursive
///@param head Root node to start search from
///@param target_id ID of target layer
Layer* findTargetLayer(Layer* head, const size_t target_id)
{
  if (!head)
    return NULL;
  if (head->layer_id_ == target_id)
    return head;
  for (size_t i = 0; i < head->child_count_; i++)
  {
    Layer* result = findTargetLayer(head->children_[i], target_id);
    if (result)
      return result;
  }
  return NULL;
}

//----------------------------------------------------------------------------------------------------------------------
///@brief Helper function to free every canvas layer allocated in memory, recursively
///@param node Head node to start freeing from
void freeLayerTree(Layer* node)
{
  if (!node)
    return;
  for (size_t i = 0; i < node->child_count_; i++)
  {
    freeLayerTree(node->children_[i]);
  }
  free(node->children_);
  free(node);
}

//----------------------------------------------------------------------------------------------------------------------
///@brief Function used to save the rendered canvas into a BMP on disk
///@param path Path to save rendered BMP to
///@param context Pointer to app context struct instance
void saveBMP(const char* path, AppContext* context)
{
  const int width = context->width_;
  const int height = context->height_;
  //Check if file can be opened
  FILE* target_write = fopen(path, "wb");
  if (!target_write)
  {
    printf(INVALID_FILE_PATH_ERROR);
    return;
  }
  size_t chain_size = 0;
  for (Layer* n = context->active_layer_; n; n = n->parent_)
    chain_size++;
  Layer** render_chain = malloc(chain_size * sizeof(Layer*));
  if (!render_chain)
  {
    context->error_code_ = MALLOC_FAILED_CODE;
    fclose(target_write);
    return;
  }
  Layer* node = context->active_layer_;
  for (size_t i = chain_size; i-- > 0; )
  {
    render_chain[i] = node;
    node = node->parent_;
  }
  uint32_t* canvas = renderCanvas(render_chain, chain_size, context);
  if (context->error_code_ == MALLOC_FAILED_CODE)
  {
    fclose(target_write);
    free(render_chain);
    return;
  }

  BmpHeader* header = malloc(sizeof(BmpHeader));
  if (!header)
  {
    fclose(target_write);
    free(render_chain);
    free(canvas);
    context->error_code_ = MALLOC_FAILED_CODE;
    return;
  }

  fillBmpHeaderDefaultValues(header, width, height);
  fwrite(header, sizeof(BmpHeader), 1, target_write); //write header

  for (int y = height - 1; y >= 0; y--) //write pixel data
  {
    fwrite(&canvas[y * width], sizeof(uint32_t), width, target_write);
  }

  fclose(target_write);
  free(render_chain);
  free(canvas);
  free(header);
  printf("Successfully saved image to %s\n", path);
}

//----------------------------------------------------------------------------------------------------------------------
///@brief Helper function used to initialize values of a few base variables, to make mainLoop() cleaner
///@param commands CommandEntry structs, one for each available command. Later used for processing user input commands
///@param head Root canvas layer, all white
void initializeBaseValues(CommandEntry* commands, Layer* head)
{
  commands[0] = (CommandEntry){"help", HELP};
  commands[1] = (CommandEntry){"load", LOAD};
  commands[2] = (CommandEntry){"crop", CROP};
  commands[3] = (CommandEntry){"place", PLACE};
  commands[4] = (CommandEntry){"undo", UNDO};
  commands[5] = (CommandEntry){"print", PRINT};
  commands[6] = (CommandEntry){"switch", SWITCH};
  commands[7] = (CommandEntry){"tree", TREE};
  commands[8] = (CommandEntry){"bmps", BMPS};
  commands[9] = (CommandEntry){"save", SAVE};
  commands[10] = (CommandEntry){"quit", QUIT};

  head->children_ = NULL;
  head->parent_ = NULL;
  head->child_count_ = 0;
  head->layer_id_ = 0;
  head->rendered_bmp_id_ = -1;
  head->rendered_bmp_coordinates_x_ = 0;
  head->rendered_bmp_coordinates_y_ = 0;
  head->blend_mode_ = 'n';
}

//----------------------------------------------------------------------------------------------------------------------
///@brief Function used to handle the "help" command, checking for correct argument counts and printing the help menu
///@param command_token_count Count of tokens the command was called with
void helpCommand(const size_t command_token_count)
{
  if (command_token_count != 1)
  {
    printf(WRONG_COMMAND_ARGUMENT_COUNT);
    return;
  }
  printf("\nAvailable commands:\n help\n load <PATH>\n"
    " crop <BMP_ID> <TOP_X> <TOP_Y> <BOTTOM_X> <BOTTOM_Y>\n place <BMP_ID> <CANVAS_X> <CANVAS_Y> <BLEND_MODE>\n"
    " undo\n print\n switch <LAYER_ID>\n tree\n bmps\n save <FILE_PATH>\n quit\n\n"
  );
}

//----------------------------------------------------------------------------------------------------------------------
///@brief Function used to handle the "switch" command, used to change the current active layer to a user specified
///one, based on layer ID
///@param target_layer_string Target layer ID to switch to, in string format (converted to long in function)
///@param head Root layer of canvas layer tree
///@param active_layer Pointer to the active layer variable of caller function
void switchCommand(const char* target_layer_string, Layer* head, Layer** active_layer)
{
  int to_long_error_code = EXIT_SUCCESS;
  const int target_layer = toLong(target_layer_string, &to_long_error_code);
  if (to_long_error_code != EXIT_SUCCESS)
  {
    printf(LAYER_NOT_FOUND_ERROR);
    return;
  }
  Layer* new_layer = findTargetLayer(head, target_layer);
  if (new_layer == NULL)
  {
    printf(LAYER_NOT_FOUND_ERROR);
    return;
  }
  *active_layer = new_layer;
  printf("Switched to layer %d\n", target_layer);
}

//----------------------------------------------------------------------------------------------------------------------
///@brief Function used to handle the "undo" command, switching back to the parent layer of the current layer
///@param command_token_count Count of tokens the command was called with
///@param active_layer Pointer to active layer variable of caller function
void undoCommand(const size_t command_token_count, Layer** active_layer)
{
  if (command_token_count != 1)
  {
    printf(WRONG_COMMAND_ARGUMENT_COUNT);
    return;
  }
  if ((*active_layer)->layer_id_ == 0)
  {
    printf(ALREADY_ROOT_LAYER_ERROR);
    return;
  }
  *active_layer = (*active_layer)->parent_;
  printf("Switched to layer %lu\n", (*active_layer)->layer_id_);
}

//----------------------------------------------------------------------------------------------------------------------
///@brief Helper function used to free all mallocs on program quit
///@param context Main app context struct tracking main variables in runtime
///@param input String on heap containing user input from the main prompt
///@param tokens Tokenized version of input
///@param command_token_count Count of command tokens
void cleanup(const AppContext* context, char* input, char** tokens, size_t command_token_count)
{
  if (input)
    free(input);
  if (tokens)
    freeSplit(tokens, command_token_count);
  if (context->bmp_library_)
    freeBMPLibrary(context->bmp_library_, context->bmp_library_size_);
  if (context->head_)
    freeLayerTree(context->head_);
}

//----------------------------------------------------------------------------------------------------------------------
///@brief Helper function used to check if a given command was called with the correct amount of arguments
///@param command_token_count Count of tokens the command was called with
///@param expected_count Expected count of tokens
bool commandTokenCountChecker(const size_t command_token_count, const int expected_count)
{
  if ((int)command_token_count != expected_count)
  {
    printf(WRONG_COMMAND_ARGUMENT_COUNT);
    return false;
  }
  return true;
}

//----------------------------------------------------------------------------------------------------------------------
///@brief Dispatcher function to handle every command available to the program
///@param context Main app context struct tracking every main variable
///@param command_token_count Count of command tokens
///@param tokens Command tokens themselves
void commandHandler(AppContext* context, const size_t command_token_count, char** tokens)
{
  switch (parseCommand(tokens[0], context->commands_, NUMBER_OF_AVAILABLE_COMMANDS))
  {
    case HELP:
      helpCommand(command_token_count);
      break;
    case LOAD:
      if (!commandTokenCountChecker(command_token_count, 2))
        break;
      context->bmp_library_ = loadBMP(tokens[1], context->bmp_library_,
        &context->bmp_library_size_, &context->error_code_);
      break;
    case BMPS:
      printBMPLibrary(command_token_count, context->bmp_library_, context->bmp_library_size_);
      break;
    case CROP:
      if (!commandTokenCountChecker(command_token_count, 6))
       break;
      context->bmp_library_ = cropBMP(context->bmp_library_, &context->bmp_library_size_,
        tokens, &context->error_code_);
      break;
    case PLACE:
      if (!commandTokenCountChecker(command_token_count, 5))
        break;
      if (validateBMPplace(tokens, context->width_, context->height_,
        context->bmp_library_size_, context->bmp_library_) == EXIT_SUCCESS)
      {
        placeBMP(&context->active_layer_, tokens, &context->highest_layer_id_, &context->error_code_);
      }
      break;
    case TREE:
      if (command_token_count != 1) //Has to check here due to function being recursive
        printf(WRONG_COMMAND_ARGUMENT_COUNT);
      else
        printLayerTree(context->head_, 0);
      break;
    case PRINT:
      printCanvas(command_token_count, context);
      break;
    case SAVE:
      if (!commandTokenCountChecker(command_token_count, 2))
        break;
      saveBMP(tokens[1], context);
      break;
    case SWITCH:
      if (!commandTokenCountChecker(command_token_count, 2))
        break;
      switchCommand(tokens[1], context->head_, &context->active_layer_);
      break;
    case UNDO:
      undoCommand(command_token_count, &context->active_layer_);
      break;
    case QUIT:
      context->running_ = false;
      break;
    default:
      printf(COMMAND_UNKNOWN_ERROR);
  }
}

//----------------------------------------------------------------------------------------------------------------------
///@brief Function used to handle user commands and call appropriate functions
///@param width Width of canvas
///@param height Height of canvas
int mainLoop(const int width, const int height)
{
  CommandEntry commands[NUMBER_OF_AVAILABLE_COMMANDS];
  Layer* head = malloc(sizeof(Layer));
  if (!head)
    return MALLOC_FAILED_CODE;

  AppContext context = {
    .width_ = width,
    .height_ = height,
    .commands_ = commands,
    .bmp_library_ = NULL,
    .bmp_library_size_ = 0,
    .head_ = head,
    .active_layer_ = head,
    .highest_layer_id_ = 0,
    .error_code_ = 0,
    .running_ = true
  };

  initializeBaseValues(commands, head);

  char* input = NULL;
  char** tokens = NULL;
  size_t token_count = 0;

  while (context.running_)
  {
    printf(" > ");
    free(input);
    freeSplit(tokens, token_count);

    input = getInput();
    if (!input)
    {
      cleanup(&context, input, tokens, token_count);
      return MALLOC_FAILED_CODE;
    }

    tokens = split(input, &token_count);
    if (!tokens || token_count == 0)
    {
      printf(COMMAND_UNKNOWN_ERROR);
      continue;
    }

    commandHandler(&context, token_count, tokens);
    if (context.error_code_ == MALLOC_FAILED_CODE)
    {
      cleanup(&context, input, tokens, token_count);
      return MALLOC_FAILED_CODE;
    }
  }

  cleanup(&context, input, tokens, token_count);
  return EXIT_SUCCESS;
}

//----------------------------------------------------------------------------------------------------------------------
///@brief Helper function used to check validity of user-supplied command line arguments when calling program
///@param argument_count Count of arguments supplied to program on execution in command line
///@param arguments Array of arguments supplied to program on execution in command line
///@return integer value of checks
int checkArgumentValidity(const int argument_count, char** arguments)
{
  if (argument_count != 3)
  {
    printf(INCORRECT_ARGUMENT_NUM_ERROR);
    return INCORRECT_ARGUMENT_NUM_CODE;
  }
  int tolong_error_code[2] = {EXIT_SUCCESS};
  const int width = (int)toLong(arguments[1], &tolong_error_code[0]);
  const int height = (int)toLong(arguments[2], &tolong_error_code[1]);
  for (size_t i = 0; i < 2; i++)
  {
    if (tolong_error_code[i] != EXIT_SUCCESS)
    {
      printf(WRONG_CANVAS_DIMENSION_ERROR);
      return WRONG_CANVAS_DIMENSION_CODE;
    }
  }
  if (width < 1 || height < 1)
  {
    printf(WRONG_CANVAS_DIMENSION_ERROR);
    return WRONG_CANVAS_DIMENSION_CODE;
  }
  return EXIT_SUCCESS;
}

//----------------------------------------------------------------------------------------------------------------------
///@brief Main function of program
///@param argc argument counter from program execution
///@param argv array of arguments from program execution
int main(const int argc, char** argv)
{
  //Check argument validity
  const int argument_validity = checkArgumentValidity(argc, argv);
  if (argument_validity == WRONG_CANVAS_DIMENSION_CODE)
    return WRONG_CANVAS_DIMENSION_CODE;
  if (argument_validity == INCORRECT_ARGUMENT_NUM_CODE)
    return INCORRECT_ARGUMENT_NUM_CODE;

  int tolong_error_code[2] = {EXIT_SUCCESS}; //Validity already confirmed in checkArgumentValidity()
  const int width = (int)toLong(argv[1], &tolong_error_code[0]);
  const int height = (int)toLong(argv[2], &tolong_error_code[1]);

  printf("\nWelcome to Image Structuring Program!\nThe canvas is %d x %d pixels.\n\n", width, height);

  //Call main program function
  if (mainLoop(width, height) == MALLOC_FAILED_CODE)
  {
    return MALLOC_FAILED_CODE;
  }
  return EXIT_SUCCESS;
}
