#include "Setting.h"
#include "DefOrg.h"
#include "OrgData.h"
#include "Sound.h"
#include "resource.h"
#include "Scroll.h"
#include "Timer.h"
#include "CommCtrl.h"
#include "Compat.h"

extern long gClickedPos;

extern bool gKeepClickedPos;
extern bool gPlayMidNote;
extern int sSmoothScroll;
//extern bool gNoteHighlights;
extern bool lockScrollToSong;

extern HWND hwndToolbar;
extern int iKeyPushDown[256];
extern unsigned char old_key[];

bool followPlayhead = true;

char timer_sw = 0;
long oplay_p;
long play_p;//現在再生位置（キャンバス）
NOTELIST *np[MAXTRACK];//現在再生準備の音符
long now_leng[MAXMELODY] = {NULL};//再生中音符の長さ
long nvol[MAXTRACK] = {0};
int s_solo = -1;
//DWORD lastDrawTime = -1;
//DWORD drawCatch = 0;
extern int sMetronome;
extern int NoteWidth;
void OrgData::PlayData(void)
{
	char end_cnt = MAXTRACK;
//	PlaySoundObject(1,1);
	//メロディの再生
	for(int i = 0; i < MAXMELODY; i++){
//	int i = 6;
		if(np[i] != NULL && play_p == np[i]->x) {//音が来た。
			if (s_solo != -1 && s_solo != i)
				continue;

			if(mute[i] == 0 || gPlayMidNote) {
				if(np[i]->y != KEYDUMMY) {
					/*if (gNoteHighlights && this->track == i) {
						if (old_key[i] != 255) iKeyPushDown[old_key[i]] = 0;
						iKeyPushDown[np[i]->y] = 1;
					}*/
					PlayOrganObject(np[i]->y,-1,i,info.tdata[i].freq, info.tdata[i].pipi);
					now_leng[i] = np[i]->length;
				}
			}
			if(np[i]->pan != PANDUMMY)
				ChangeOrganPan(np[i]->y,np[i]->pan,i);
			if(np[i]->volume != VOLDUMMY) {
				if (gCompatFlags & COMPAT_CS_VOLUME_BUG) {
					nvol[i] = np[i]->volume;
				} else {
					ChangeOrganVolume(np[i]->y, np[i]->volume * ((gCompatFlags & COMPAT_OLD_VOLUME) ? 0x7F : 100) / 0x7F, i);
				}
			}
			np[i] = np[i]->to;//次の音符を指す
		}
		if(now_leng[i] == 0) {
			//if (gNoteHighlights && this->track == i && old_key[i] != 255) iKeyPushDown[old_key[i]] = 0;
			PlayOrganObject(NULL,2,i,info.tdata[i].freq, info.tdata[i].pipi);
		}
		if(now_leng[i] > 0) now_leng[i]--;
		if(gCompatFlags & COMPAT_CS_VOLUME_BUG && np[i])
			ChangeOrganVolume(np[i]->y, nvol[i] * ((gCompatFlags & COMPAT_OLD_VOLUME) ? 0x7F : 100) / 0x7F, i);
	}
	//ドラムの再生
	for(int i = MAXMELODY; i < MAXTRACK; i++) {
		if (s_solo != -1 && s_solo != i)
			continue;

		if(np[i] != NULL && play_p == np[i]->x) {//音が来た。
			if(np[i]->y != KEYDUMMY) {//ならす
				if (mute[i] == 0 || gPlayMidNote) {
					/*if (gNoteHighlights && this->track == i) {
						if (old_key[i] != 255) iKeyPushDown[old_key[i]] = 0;
						iKeyPushDown[np[i]->y] = 1;
					}*/
					PlayDramObject(np[i]->y, 1, i - MAXMELODY);
				}
			}
			if(np[i]->pan != PANDUMMY)
				ChangeDramPan(np[i]->pan,i-MAXMELODY);
			if(np[i]->volume != VOLDUMMY) {
				if (gCompatFlags & COMPAT_CS_VOLUME_BUG) {
					nvol[i] = np[i]->volume;
				} else {
					ChangeDramVolume(np[i]->volume * ((gCompatFlags & COMPAT_OLD_VOLUME) ? 0x7F : 100) / 0x7F,i-MAXMELODY);
				}
			}
			np[i] = np[i]->to;//次の音符を指す
		}
		if(gCompatFlags & COMPAT_CS_VOLUME_BUG && np[i])
			ChangeDramVolume(nvol[i] * ((gCompatFlags & COMPAT_OLD_VOLUME) ? 0x7F : 100) / 0x7F, i-MAXMELODY);
		/*if (gNoteHighlights && this->track == i && !IsDramPlaying(i - MAXMELODY) && old_key[i] != 255) {
			iKeyPushDown[old_key[i]] = 0;
		}*/
	}
	//プレイヤーに表示
	//自動スクロール
	/*if(actApp){//アクティブの時だけ
		
	}*/

	if (sMetronome) {
		if (play_p % (info.line * info.dot) == 0) {
			PlaySoundObject(1, 1);
			//PlaySound("METRO01", GetModuleHandle(NULL), SND_RESOURCE | SND_ASYNC);
		}
		else if (play_p % info.dot == 0) {
			PlaySoundObject(2, 1);
			//PlaySound("METRO02", GetModuleHandle(NULL), SND_RESOURCE | SND_ASYNC);
		}
	}
	oplay_p = play_p;
	play_p++;
	if(play_p >= info.end_x) {
		int p = oplay_p;
		play_p = info.repeat_x; // ++されるので
		SetPlayPointer(play_p);
		oplay_p = p;
	}

}
void OrgData::SetPlayPointer(long x)
{
	int i;
	for(i = 0; i < MAXTRACK; i++){
		np[i] = info.tdata[i].note_list;
		while(np[i] != NULL && np[i]->x < x)np[i] = np[i]->to; // 見るべき音符を設定		
	}
	play_p = x;
	oplay_p = x;
}
void OrgData::GetPlayPos(long* playpos, long *oplaypos) {
	if (playpos != NULL) *playpos = play_p;
	if (oplaypos != NULL) *oplaypos = oplay_p;
}

void StartPlayingSong(long pos) {
	MUSICINFO mi;

	if (!timer_sw) {
		Rxo_StopAllSoundNow();

		if (!gDeviceInitialized) {
			MessageBox(hWnd, "Unable to open audio device", "Error", MB_ICONERROR | MB_OK);
			return;
		}

		if (pos == -1) {
			long hp;
			if (lockScrollToSong) {
				scr_data.GetScrollPosition(&hp, NULL);
			}
			else {
				org_data.GetPlayPos(&hp, NULL);
			}
			pos = hp;
			org_data.SetPlayPointer(hp);
		}
		else {
			org_data.SetPlayPointer(pos);
		}
		
		InitMMTimer();
		org_data.GetMusicInfo(&mi);
		StartTimer(mi.wait, pos);

		// Set up mid note track stuff
		if (gPlayMidNote) {
			for (int i = 0; i < MAXMELODY; i++) {
				if (s_solo != -1 && s_solo != i)
					continue;

				unsigned char vol = VOLDUMMY;
				unsigned char pan = PANDUMMY;

				// Pizzicato channels still have weird behavior that this doesn't account for,
				// but I'm not gonna fix it because I don't feel like it and it's barely noticeable
				NOTELIST* note = (mi.tdata[i].pipi && !(gCompatFlags & COMPAT_CS_PIZZICATO)) ? org_data.FindLastOrgNoteKey(i, play_p) : org_data.FindOrgNoteLength(i, play_p);
				if (note != NULL && note->x < play_p && (org_data.mute[i] == 0 || gPlayMidNote)) {
					unsigned char y = note->y;

					now_leng[i] = (note->x + note->length) - play_p;
					int played_len = (play_p - note->x) * mi.wait;

					ResumeOrganObject(y, i, mi.tdata[i].freq, mi.tdata[i].pipi, played_len);

					while (note != NULL && note->x < play_p) {
						if (note->volume != VOLDUMMY)
							vol = note->volume;

						if (note->pan != PANDUMMY)
							pan = note->pan;

						note = note->to;
					}

					if (pan != PANDUMMY) ChangeOrganPan(y, pan, i);
					if (vol != VOLDUMMY) ChangeOrganVolume(y, vol * ((gCompatFlags & COMPAT_OLD_VOLUME) ? 0x7F : 100) / 0x7F, i);
				}
			}
			for (int i = MAXMELODY; i < MAXTRACK; i++) {
				if (s_solo != -1 && s_solo != i)
					continue;

				unsigned char vol = VOLDUMMY;
				unsigned char pan = PANDUMMY;

				NOTELIST* note = org_data.FindLastOrgNoteKey(i, play_p);
				if (note != NULL && note->x < play_p && (org_data.mute[i] == 0 || gPlayMidNote)) {
					int played_len = (play_p - note->x) * mi.wait;

					ResumeDramObject(note->y, i - MAXMELODY, played_len);

					while (note != NULL && note->x < play_p) {
						if (note->volume != VOLDUMMY)
							vol = note->volume;

						if (note->pan != PANDUMMY)
							pan = note->pan;

						note = note->to;
					}

					if (pan != PANDUMMY) ChangeDramPan(pan, i - MAXMELODY);
					if (vol != VOLDUMMY) ChangeDramVolume(vol * ((gCompatFlags & COMPAT_OLD_VOLUME) ? 0x7F : 100) / 0x7F, i - MAXMELODY);
				}
			}
		}

		timer_sw = 1;
		UpdateToolbarStatus();
	}
}
void StopPlayingSong(void) {
	if (timer_sw) {
		QuitMMTimer();
		Rxo_StopAllSoundNow();
		timer_sw = 0;

		long playPos;
		org_data.GetPlayPos(NULL, &playPos);

		if (lockScrollToSong) {
			MUSICINFO mi;
			org_data.GetMusicInfo(&mi);

			long hp = sSmoothScroll ? playPos : ((playPos / (mi.dot * mi.line)) * (mi.dot * mi.line));
			scr_data.SetHorzScroll(hp);
			org_data.SetPlayPointer(hp);

			UpdateStatusBar(true);
			UpdateToolbarStatus();
			return;
		}

		if (gKeepClickedPos) {
			org_data.SetPlayPointer(gClickedPos);
			playPos = gClickedPos;
		} else {
			gClickedPos = playPos;
		}

		if (followPlayhead) {
			long hpos;
			scr_data.GetScrollPosition(&hpos, NULL);

			int half = (WWidth - KEYWIDTH) / NoteWidth / 2;
			int middle = playPos - half;

			if (middle > hpos || playPos < hpos) {
				if (middle < 0) middle = 0;
				scr_data.SetHorzScroll(middle);
			}
		}

		UpdateStatusBar(true);
		UpdateToolbarStatus();
	}
}