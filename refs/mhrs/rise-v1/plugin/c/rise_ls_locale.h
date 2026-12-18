#ifndef RISE_LS_LOCALE_H
#define RISE_LS_LOCALE_H

unsigned ml_ls_use_english(void);
#define LS_TEXT(zh,en) (ml_ls_use_english() ? (en) : (zh))

#endif
