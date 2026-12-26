#ifndef GFX_CLOUD_H
#define GFX_CLOUD_H

#include "battle/eft_task.h"

void Cloud_Init(EftTask *task, void *param);
void Cloud_Term(EftTask *task);
void Cloud_Update(EftTask *task);
void Cloud_Reset(EftTask *task);
void Cloud_Stub(EftTask *task);
void Cloud_Draw(void);

extern EftClass gCloudClass;

#endif
