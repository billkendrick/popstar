/*
  popstar.c

  Pop Star

  By Bill Kendrick
  bill@newbreedsoftware.com
  http://www.newbreedsoftware.com/

  June 27, 2006 - June 29, 2006
*/

#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include "SDL.h"
#include "SDL_image.h"
#include "SDL_mixer.h"
#include "time.h"
#include "math.h"

#define WIDTH 640
#define HEIGHT 480
#define FPS 20
#define MAX_STARS 16
#define POP_TIME 2 * FPS
#define LEVEL_TEXT_TIME 5 * FPS

#define MAX_X_SPEED (star_width >> 2)
#define MAX_Y_SPEED (star_height >> 2)

/* Image data: */

enum {
  IMG_TITLE,
  IMG_BKGD,
  IMG_STARS,
  IMG_CURSOR,
  IMG_BONUS,
  IMG_LEVEL_COMPLETE,
  IMG_LEVEL_INCOMPLETE,
  IMG_GAMEOVER,
  NUM_IMAGES
};

#define IMG_PREFIX DATA_PREFIX "images/"

char * img_names[NUM_IMAGES] = {
  IMG_PREFIX "title.png",
  IMG_PREFIX "bkgd.png",
  IMG_PREFIX "stars.png",
  IMG_PREFIX "cursor.png",
  IMG_PREFIX "bonus.png",
  IMG_PREFIX "complete.png",
  IMG_PREFIX "incomplete.png",
  IMG_PREFIX "gameover.png"
};

/* Star type: */

typedef struct star_ {
  int alive;
  int selected;
  int x, y;
  int xm, ym;
  int spin;
  int spinm;
  int color;
} star_type;

typedef struct pop_ {
  int life;
  int x, y;
  int xm, ym;
  int color;
} pop_type;

typedef struct bonus_ {
  int life;
  int x, y;
} bonus_type;


/* Globals: */

SDL_Surface * screen;
SDL_Surface * images[NUM_IMAGES];
int star_width, star_height;
int use_sound;

star_type stars[MAX_STARS];
pop_type pops[MAX_STARS];
bonus_type bonuses[MAX_STARS];
int stars_selected[MAX_STARS];
int num_stars_selected;
int cursor_star, cursor_spin, blink;
int level;
int score;


/* Local function prototypes: */

int setup(int argc, char * argv[]);
void setdown(void);
int title(void);
void init_game(void);
void init_level(void);
void add_star(void);
void add_pop(int x, int y, int xm, int ym, int color);
void add_bonus(int x, int y);
int game(void);
void pick_star(int want_angle);
int myrand(int max);
void draw_line(int x1, int y1, int x2, int y2);
void draw_line_piece(int x, int y);
#define myabs(x) (x < 0 ? -x : x)
#define mymax(a, b) (a > b ? a : b)
int intersect(int ax1, int ay1, int ax2, int ay2,
              int bx1, int by1, int bx2, int by2);
int inside(int x, int y);


/* --- MAIN! --- */

int main(int argc, char * argv[])
{
  int quit, ret;
  
  if (setup(argc, argv) == 0)
  {
    quit = 0;
    
    do
    {
      quit = title();

      if (!quit)
	quit = game();
    }
    while (!quit);

    ret = 0;
  }
  else
  {
    ret = 1;
  }
 
  setdown();

  return(ret);
}


/* Title screen: */

int title(void)
{
  int quit, done;
  SDL_Event event;
  SDLKey key;

  SDL_BlitSurface(images[IMG_TITLE], NULL, screen, NULL);
  SDL_Flip(screen);

  quit = 0;
  done = 0;

  do
  {
    SDL_WaitEvent(&event);

    if (event.type == SDL_QUIT)
      done = quit = 1;
    else if (event.type == SDL_KEYDOWN)
    {
      key = event.key.keysym.sym;

      if (key == SDLK_SPACE || key == SDLK_RETURN)
	done = 1;
      else if (key == SDLK_ESCAPE)
	done = quit = 1;
    }
  }
  while (!done);

  return(quit);
}


/* --- GAME LOOP! --- */

int game(void)
{
  int quit, done;
  int i, j, k;
  int x1, y1, x2, y2;
  int u1, v1, u2, v2;
  SDL_Event event;
  int img;
  int num_stars_left;
  int advance_level;
  Uint32 timenow, timethen;
  SDLKey key;
  SDL_Rect src, dest;

  quit = 0;
  done = 0;
  cursor_spin = 0;
  blink = 0;
  advance_level = 0;

  init_game();
  init_level();

  do
  {
    timethen = SDL_GetTicks();

    
    /* HANDLE EVENTS: */
    
    while (SDL_PollEvent(&event) > 0)
    {
      if (event.type == SDL_QUIT)
	done = quit = 1;
      else if (event.type == SDL_KEYDOWN)
      {
	key = event.key.keysym.sym;

	/* Up/Down/Left/Right moves cursor: */
	
	if (key == SDLK_LEFT)
	  pick_star(0);
	else if (key == SDLK_RIGHT)
	  pick_star(180);
	else if (key == SDLK_UP)
	  pick_star(90);
	else if (key == SDLK_DOWN)
	  pick_star(-90);
	else if ((key == SDLK_SPACE || key == SDLK_RETURN) &&
		 advance_level == 0)
	{
	  /* Space/Enter selects current star: */

	  if (stars[cursor_star].selected == 0)
	  {
	    /* Selecting a new star... */
		  
	    stars_selected[num_stars_selected] = cursor_star;
	    num_stars_selected++;
	    stars[cursor_star].selected = 1;
	  }
	  else if (cursor_star == stars_selected[0] &&
		   num_stars_selected >= 3)
	  {
	    /* If we select the first star again, and make a polygon! */

            /* Remove any stars within, for bonus! */

            for (i = 0; i < MAX_STARS; i++)
	    {
	      if (stars[i].alive == 1 && stars[i].selected == 0 &&
		  inside(stars[i].x, stars[i].y))
	      {
	        stars[i].alive = 0;
	        stars[i].selected = 0;

		add_bonus(stars[i].x >> 4, stars[i].y >> 4);
	        add_pop(stars[i].x >> 4, stars[i].y >> 4,
			stars[i].xm >> 4, stars[i].ym >> 4,
			stars[i].color);
	      }
	    }

            /* Remove the stars that formed the polygon: */
		  
	    for (i = 0; i < num_stars_selected; i++)
	    {
	      stars[stars_selected[i]].alive = 0;
	      stars[stars_selected[i]].selected = 0;

	      add_pop(stars[stars_selected[i]].x >> 4,
		      stars[stars_selected[i]].y >> 4,
	              stars[stars_selected[i]].xm >> 4,
		      stars[stars_selected[i]].ym >> 4,
		      stars[stars_selected[i]].color);

	      stars_selected[i] = -1;
	    }
	    num_stars_selected = 0;


	    /* Try to select another floating star: */
	    
	    cursor_star = -1;
	    for (i = 0; i < MAX_STARS && cursor_star == -1; i++)
	    {
	      if (stars[i].alive)
		cursor_star = i;
	    }


	    /* No more to select?  Advance to next level! */
	    
	    if (cursor_star == -1)
	    {
	      advance_level = LEVEL_TEXT_TIME;
	    }
	  }
	}
	else if (key == SDLK_ESCAPE)
	{
	  /* Escape aborts & returns to title: */
		
	  done = 1;
	}
      }
    }
    

    /* Move all of the stars: */

    num_stars_left = 0;
    
    for (i = 0; i < MAX_STARS; i++)
    {
      if (stars[i].alive)
      {
	/* Keep track of how many stars are left: */

	num_stars_left++;
	
	
	/* Move the stars around the screen: */
	      
	stars[i].x += stars[i].xm;
	stars[i].y += stars[i].ym;


	/* Keep them in-bounds; bounce them, if necessary: */
	
	if ((stars[i].x >> 4) < star_width / 2)
	{
	  stars[i].x = (star_width / 2) << 4;
	  stars[i].xm = -stars[i].xm;
	}
	else if ((stars[i].x >> 4) > WIDTH - (star_width / 2))
	{
	  stars[i].x = (WIDTH - (star_width / 2)) << 4;
	  stars[i].xm = -stars[i].xm;
	}

	if ((stars[i].y >> 4) < star_height / 2)
	{
	  stars[i].y = (star_height / 2) << 4;
	  stars[i].ym = -stars[i].ym;
	}
	else if ((stars[i].y >> 4) > HEIGHT - (star_height / 2))
	{
	  stars[i].y = (HEIGHT - (star_height / 2)) << 4;
	  stars[i].ym = -stars[i].ym;
	}


	/* Unselected stars spin wildly: */
	
	if (stars[i].selected == 0)
	{
	  stars[i].spin += stars[i].spinm;
          if (stars[i].spin < 0)
	    stars[i].spin = 31;
	  else if (stars[i].spin >= 32)
	    stars[i].spin = 0;
	}
      }
    }


    /* Switch to next level if there aren't enough stars left to make a poly: */

    if (num_stars_left < 3 && advance_level == 0)
    {
      advance_level = LEVEL_TEXT_TIME;
    }
    
    
    /* Move pops and bonuses: */

    for (i = 0; i < MAX_STARS; i++)
    {
      if (pops[i].life > 0)
      {
	pops[i].life--;
	pops[i].x = pops[i].x + pops[i].xm;
	pops[i].y = pops[i].y + pops[i].ym;
      }
      
      if (bonuses[i].life > 0)
      {
	bonuses[i].life--;
	bonuses[i].y--;
      }
    }



    /* Advance to next level, after end-of-level counter is done: */

    if (advance_level > 0)
    {
      advance_level--;

      if (advance_level == 0)
      {
        level++;
        init_level();
      }
    }


    /* Check for any line intersections, and kill those lines: */

    for (i = 0; i < num_stars_selected - 1; i++)
    {
      x1 = stars[stars_selected[i]].x;
      y1 = stars[stars_selected[i]].y;
      x2 = stars[stars_selected[i + 1]].x;
      y2 = stars[stars_selected[i + 1]].y;

      for (j = 0; j < num_stars_selected - 1; j++)
      {
	if (j != i)
	{
	  u1 = stars[stars_selected[j]].x;
	  v1 = stars[stars_selected[j]].y;
	  u2 = stars[stars_selected[j + 1]].x;
	  v2 = stars[stars_selected[j + 1]].y;
	
          if (intersect(x1, y1, x2, y2, u1, v1, u2, v2))
          {
	    /* Unselect the stars that caused an intersection: */

	    stars[stars_selected[j]].selected = 0;
	    stars[stars_selected[j + 1]].selected = 0;


	    /* And remove them from the selection list: */

	    for (k = j; k < num_stars_selected - 2; k++)
	      stars_selected[k] = stars_selected[k + 2];

	    num_stars_selected = num_stars_selected - 2;


	    /* Advance in the loop, too: */

	    j = j + 2;
	  }
	}
      }
    }


    /* Keep animating spinning cursor, and flashing blinking objects... */
    
    cursor_spin = (cursor_spin + 1) % 20;
    blink = !blink;


    /* DRAW THE SCREEN: */

    /* Clear the screen (redraw background) */
    
    SDL_BlitSurface(images[IMG_BKGD], NULL, screen, NULL);


    /* Draw any lines between connected stars: */
    
    for (i = 0; i < num_stars_selected - 1; i++)
    {
      draw_line(stars[stars_selected[i]].x, stars[stars_selected[i]].y,
		stars[stars_selected[i + 1]].x, stars[stars_selected[i + 1]].y);
    }


    /* Draw a flashing line between the star under the cursor, and
       the last selected star: */

    if (blink &&
	num_stars_selected > 0 &&
        cursor_star != stars_selected[num_stars_selected - 1])
    {
      draw_line(stars[stars_selected[num_stars_selected - 1]].x,
		stars[stars_selected[num_stars_selected - 1]].y,
		stars[cursor_star].x,
		stars[cursor_star].y);
    }


    /* Draw the stars: */
    
    for (i = 0; i < MAX_STARS; i++)
    {
      if (stars[i].alive &&
          (advance_level == 0 || blink))
      {
	/* Draw the cursor under the selected star: */
	/* (Unless there are not enough to make a poly */
	      
	if (cursor_star == i && advance_level == 0)
	{
	  src.x = (cursor_spin >> 2) * star_width;
	  src.y = 0;
	  src.w = star_width;
	  src.h = star_height;
	  
	  dest.x = (stars[i].x >> 4) - (star_width >> 1);
	  dest.y = (stars[i].y >> 4) - (star_height >> 1);
	
	  SDL_BlitSurface(images[IMG_CURSOR], &src, screen, &dest);
	}


	/* Draw the star in the appopriate color and at the proper angle: */
	
	src.x = ((stars[i].spin >> 2) % 4) * star_width;
	src.y = ((((stars[i].spin >> 2) / 4) + (stars[i].color * 2)) *
		 star_height);
	src.w = star_width;
	src.h = star_height;

	dest.x = (stars[i].x >> 4) - (star_width >> 1);
	dest.y = (stars[i].y >> 4) - (star_height >> 1);
	
	SDL_BlitSurface(images[IMG_STARS], &src, screen, &dest);
      }
    }


    /* Draw pops: */

    for (i = 0; i < MAX_STARS; i++)
    {
      if (pops[i].life > 0)
      {
	int x, y, cx, cy, xx, yy, mult;

	mult = POP_TIME - pops[i].life + 1;

	cx = pops[i].x;
	cy = pops[i].y;
	
	for (y = 0; y < star_height; y++)
	{
	  for (x = 0; x < star_width; x++)
	  {
	    src.x = (((stars[i].spin >> 2) % 4) * star_width) + x;
	    src.y = ((((stars[i].spin >> 2) / 4) + (stars[i].color * 2)) *
		     star_height) + y;

	    if (mult < POP_TIME / 2)
	    {
	      src.w = 2;
	      src.h = 2;
	    }
	    else
	    {
	      src.w = 1;
	      src.h = 1;
	    }

	    xx = x - (star_width >> 1);
	    yy = y - (star_height >> 1);
	    
	    dest.x = cx + (xx * mult);
	    dest.y = cy + (yy * mult);

	    SDL_BlitSurface(images[IMG_STARS], &src, screen, &dest);
	  }
	}
      }
    }


    /* Draw bonuses: */

    for (i = 0; i < MAX_STARS; i++)
    {
      if (bonuses[i].life > 0)
      {
	dest.x = bonuses[i].x - (images[IMG_BONUS]->w >> 1);
	dest.y = bonuses[i].y - (images[IMG_BONUS]->h >> 1);

	SDL_BlitSurface(images[IMG_BONUS], NULL, screen, &dest);
      }
    }


    /* Show end-of-level notice: */

    if (advance_level > 0)
    {
      if (num_stars_left == 0)
        img = IMG_LEVEL_COMPLETE;
      else
        img = IMG_LEVEL_INCOMPLETE;
	
      dest.x = (WIDTH - images[img]->w) / 2;
      dest.y = (HEIGHT - images[img]->h) / 2;

      SDL_BlitSurface(images[img], NULL, screen, &dest);
    }
    
    
    /* Flip the screen! */
    
    SDL_Flip(screen);


    /* THROTTLE FOR FRAMERATE: */

    timenow = SDL_GetTicks();
    if (timenow - timethen < (1000 / FPS))
      SDL_Delay(timethen + (1000 / FPS) - timenow);
  }
  while (!done);
  
  return(quit);
}


/* Draw a line between two x/y positions (in "<< 4" fixed point space!) */

void draw_line(int x1, int y1, int x2, int y2)
{
  int dx, dy, y;
  float m, b;

  x1 >>= 4;
  y1 >>= 4;
  x2 >>= 4;
  y2 >>= 4;

  dx = x2 - x1;
  dy = y2 - y1;

  if (dx != 0)
  {
    m = ((float) dy) / ((float) dx);
    b = y1 - m * x1;;

    if (x2 >= x1)
      dx = 1;
    else
      dx = -1;

    while (x1 != x2)
    {
      y1 = m * x1 + b;
      y2 = m * (x1 + dx) + b;

      if (y1 > y2)
      {
	y = y1;
	y1 = y2;
	y2 = y;
      }

      for (y = y1; y <= y2; y++)
        draw_line_piece(x1, y);

      x1 = x1 + dx;
    }
  }
  else
  {
    if (y1 > y2)
    {
      y = y1;
      y1 = y2;
      y2 = y;
    }

    for (y = y1; y <= y2; y++)
      draw_line_piece(x1, y);
  }
}


/* Draw a piece of a line: */

void draw_line_piece(int x, int y)
{
  SDL_Rect rect;

  rect.x = x;
  rect.y = y;
  rect.w = 2;
  rect.h = 2;

  /* FIXME: Something cooler? */

  SDL_FillRect(screen, &rect, SDL_MapRGB(screen->format, 255, 255, 255));
}


/* Select the nearest star in the direction the user pointed w/ arrow keys: */

#define PI 3.1415926

void pick_star(int want_angle)
{
  int i, next_star;
  int x1, y1, x2, y2;
  int dist, best_dist;
  int this_angle, angle_diff;

  next_star = -1;
  best_dist = INT_MAX;

  for (i = 0; i < MAX_STARS; i++)
  {
    /* Check all live stars (not already selected by the cursor) */
	  
    if (stars[i].alive && i != cursor_star &&
	(stars[i].selected == 0 ||
	 (num_stars_selected >= 3 && stars_selected[0] == i)))
    {
      /* If it's in the right direction... */

      x1 = stars[i].x;
      y1 = stars[i].y;
      x2 = stars[cursor_star].x;
      y2 = stars[cursor_star].y;
      
      this_angle = atan2(y2 - y1, x2 - x1) * 180 / PI;

      angle_diff = (this_angle - want_angle);
      if (angle_diff < 0)
	angle_diff += 360;

      if (angle_diff >= (360 - 45) || angle_diff <= 45)
      {
	/* Determine its distance (in "<< 4" fixed-point space): */
	
	dist = sqrt(((x1 - x2) * (x1 - x2)) + ((y1 - y2) * (y1 - y2)));


	/* If it's the closest so far, make it our candidate: */
	
	if (dist < best_dist)
	{
	  best_dist = dist;
	  next_star = i;
	}
      }
    }
  }


  /* If we found a close one, select it! */

  if (next_star != -1)
    cursor_star = next_star;
}


/* Init a new game: */

void init_game(void)
{
  level = 1;
  score = 0;
}


/* Init a new level: */

void init_level(void)
{
  int i;


  /* Clear out all stars, pops, bonuses and the star selection: */
  
  for (i = 0; i < MAX_STARS; i++)
  {
    stars[i].alive = 0;
    stars_selected[i] = -1;
    pops[i].life = 0;
    bonuses[i].life = 0;
  }
  
  num_stars_selected = 0;


  /* Select the first star: */

  cursor_star = 0;


  /* Add some stars (the higher the level, the more stars) */
  
  for (i = 0; i < (level * 2) + 1 && i < MAX_STARS; i++)
  {
    add_star();
  }
}


/* Add a new star: */

void add_star(void)
{
  int i, found;
  int side;
  int speedx, speedy;


  /* Find a slot to store a new star: */

  found = -1;
  for (i = 0; i < MAX_STARS && found == -1; i++)
  {
    if (stars[i].alive == 0)
      found = i;
  }

  if (found != -1)
  {
    /* Activate the star: */

    stars[found].alive = 1;
    stars[found].selected = 0;


    /* Pick random speeds, based on the level: */

    do
    {
      speedx = (myrand(level * 7) - (level * 3)) << 2;
      speedy = (myrand(level * 7) - (level * 3)) << 2;
    }
    while (speedx > MAX_X_SPEED << 4 || speedy > MAX_Y_SPEED << 4);


    /* Pick a random side for the star to appear on: */

    side = myrand(4);

    if (side == 0 || side == 2)
    {
      /* Top or bottom: */

      stars[found].x = myrand(WIDTH) << 4;
      stars[found].xm = speedx;

      if (side == 0)
      {
        stars[found].y = (-star_height) << 4;
        stars[found].ym = myabs(speedy);
      }
      else
      {
	stars[found].y = (HEIGHT + star_height) << 4;
	stars[found].ym = -myabs(speedy);
      }
    }
    else
    {
      /* Right or left: */

      stars[found].y = myrand(HEIGHT) << 4;
      stars[found].ym = speedy;

      if (side == 1)
      {
        stars[found].x = (-star_width) << 4;
        stars[found].xm = myabs(speedx);
      }
      else
      {
	stars[found].x = (WIDTH + star_width) << 4;
	stars[found].xm = -myabs(speedx);
      }
    }
   

    /* Start with a random spin and color: */

    stars[found].spin = myrand(8);
    stars[found].color = myrand(4);


    /* Pick a random (non-stationary) spin speed and direction: */

    do
    {
      stars[found].spinm = myrand(9) - 4;
    }
    while (stars[found].spinm == 0);
  }
}


/* Add a new pop: */

void add_pop(int x, int y, int xm, int ym, int color)
{
  int i, found;


  /* Find a slot to store a new pop: */

  found = -1;
  for (i = 0; i < MAX_STARS && found == -1; i++)
  {
    if (pops[i].life == 0)
      found = i;
  }

  if (found != -1)
  {
    /* Activate the pop: */

    pops[found].life = POP_TIME;
    pops[found].x = x;
    pops[found].y = y;
    pops[found].xm = xm;
    pops[found].ym = ym;
    pops[found].color = color;
  }
}


/* Add a new bonus: */

void add_bonus(int x, int y)
{
  int i, found;


  /* Find a slot to store a new pop: */

  found = -1;
  for (i = 0; i < MAX_STARS && found == -1; i++)
  {
    if (bonuses[i].life == 0)
      found = i;
  }

  if (found != -1)
  {
    /* Activate the bonus: */

    bonuses[found].life = POP_TIME;
    bonuses[found].x = x;
    bonuses[found].y = y;
  }
}


/* Set up the app! */

int setup(int argc, char * argv[])
{
  int i;
  int err;
  SDL_Surface * tmp_surf;

  /* FIXME: Check cmd-line args */

  err = 0;


  /* Init SDL video and sound, and mixer... */
  
  if (SDL_Init(SDL_INIT_VIDEO) < 0)
  {
    fprintf(stderr, "Error init'ing video: %s\n", SDL_GetError());
    err = 1;
  }

  if (err == 1 || SDL_Init(SDL_INIT_AUDIO) < 0)
  {
    fprintf(stderr, "Warning: Error init'ing sound: %s\n", SDL_GetError());
    use_sound = 0;
  }
  else
    use_sound = 1;

  if (use_sound)
  {
    if (Mix_OpenAudio(44100, AUDIO_S16SYS, 2, 2048) < 0)
    {
      fprintf(stderr, "Warning: Error opening sound: %s\n", SDL_GetError());
      use_sound = 0;
    }
  }


  /* Open a display or window: */
  
  /* if (err == 0 && use_fullscreen) */ /* FIXME: Handle this */

  /* if (err == 0 && use_fullscreen == 0) */
  {
    screen = SDL_SetVideoMode(WIDTH, HEIGHT, 16, SDL_SWSURFACE);
  }

  if (screen == NULL)
  {
    fprintf(stderr, "Error opening screen: %s\n", SDL_GetError());
    err = 1;
  }
  

  /* Load all images: */
  
  for (i = 0; i < NUM_IMAGES && !err; i++)
  {
    tmp_surf = IMG_Load(img_names[i]);
    if (tmp_surf == NULL)
    {
      err = 1;
      images[i] = NULL;
      fprintf(stderr, "Error loading %s: %s\n", img_names[i], SDL_GetError());
    }
    else
    {
      images[i] = SDL_DisplayFormatAlpha(tmp_surf);
      SDL_FreeSurface(tmp_surf);

      if (images[i] == NULL)
      {
	err = 1;
	fprintf(stderr, "Error converting %s: %s\n",
	        img_names[i], SDL_GetError());
      }
    }
  }


  /* Determine width/height of stars (they're on a 4x8 panel) */

  if (images[IMG_STARS] != NULL)
  {
    star_width = images[IMG_STARS]->w / 4;
    star_height = images[IMG_STARS]->h / 8;
  }


  /* Seed the random number generator: */
  
  srand(time(NULL));

  return(err);
}


/* Shut down! */

void setdown(void)
{
  int i;


  /* Free all images: */
  
  for (i = 0; i < NUM_IMAGES; i++)
  {
    if (images[i] != NULL)
    {
      SDL_FreeSurface(images[i]);
      images[i] = NULL;
    }
  }


  /* Quit! */
  
  SDL_Quit();
}


/* Random number: */

int myrand(int max)
{
  return (rand() % max);
}


/* Segment intersection: */

/* Base on: http://groups.google.com/group/comp.graphics.algorithms/tree/browse_frm/thread/3821038110407e69/121714cbcbad8da7?rnum=1&_done=%2Fgroup%2Fcomp.graphics.algorithms%2Fbrowse_frm%2Fthread%2F3821038110407e69%2F121714cbcbad8da7%3Ftvc%3D1%26#doc_863c869641ad19a2 */

int intersect(int ax1, int ay1, int ax2, int ay2,
              int bx1, int by1, int bx2, int by2)
{
  int dpx, dpy, qax, qay, qbx, qby, d, la, lb;

  dpx = bx1 - ax1;
  dpy = by1 - ay1;

  qax = ax2 - ax1;
  qay = ay2 - ay1;

  qbx = bx2 - bx1;
  qby = by2 - by1;


  /* Instead of dividing la and lb by d and testing
     for 0 <= la <= 1 and 0 <= lb <= 1, the abs() tests below are faster
     and work with integers: */

  d = qay * qbx - qby * qax;

  la = (qbx * dpy - qby * dpx);
  lb = (qax * dpy - qay * dpx);

  if (myabs(la) < myabs(d) && myabs(lb) < myabs(d))
    return(1);
  else
    return(0);
}


/* Is a star inside the polygon formed by the selected stars? */

/* Based on: http://astronomy.swin.edu.au/~pbourke/geometry/insidepoly/
   (Solution 1 (2D), pnpoly() by Randolph Franklin) */

int inside(int x, int y)
{
  int i, j, c;
  int xpi, ypi, xpj, ypj;
  c = 0;

  for (i = 0, j = num_stars_selected - 1; i < num_stars_selected; j = i++)
  {
    xpi = stars[stars_selected[i]].x;
    ypi = stars[stars_selected[i]].y;
    xpj = stars[stars_selected[j]].x;
    ypj = stars[stars_selected[j]].y;

    if ((((ypi <= y) && (y < ypj)) || ((ypj <= y) && (y < ypi))) &&
        (x < (xpj - xpi) * (y - ypi) / (ypj - ypi) + xpi))
    {
      c = !c;
    }
  }

  return(c);
}

