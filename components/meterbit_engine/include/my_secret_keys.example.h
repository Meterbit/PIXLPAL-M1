/**
 * @file my_secret_keys.example.h
 * @brief Template for my_secret_keys.h, the private file that holds your API keys.
 *
 * The first build copies this file to my_secret_keys.h, in this same folder.
 * Put your keys in that copy, and only for the services you use. Git ignores it.
 *
 * Do NOT put real keys in this file: it is public.
 */
#ifndef MY_SECRET_KEYS_H
#define MY_SECRET_KEYS_H

static const char github_Token[] = "place your github PAT token here ";                 // GitHub account settings > Developer settings
static const char openai_key[] = "place your openAI API key here ";                     // https://platform.openai.com/account/api-keys
static const char *api_fooball_token_key = "place your api-football api key here ";     // https://www.api-football.com/pricing
static const char finnhubApiKey[] = "place your finn hub api key here ";                // https://finnhub.io/register
static const char GNewsAPIKey[] = "place your GNews API key here";                      // https://gnews.io
#endif

#ifndef PIXELLAB_API_KEY
#define PIXELLAB_API_KEY
static const char pixellab_token[] = "Insert your pixellab api key here";               // https://pixellab.ai
#endif

#ifndef POLYGON_API_KEY
#define POLYGON_API_KEY
static const char polygon_token[] = "place your Polygon API key here";                  // https://polygon.io
#endif
