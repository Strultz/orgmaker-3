#include <string.h>
#include "Setting.h"
#include "Gdi.h"
#include "DefOrg.h"
#include "OrgData.h"
#include <stdio.h>
#include "Sound.h"
#include "resource.h"
#include "Scroll.h"
#include "rxoFunction.h"

extern long gClickedPos;

//曲のPATHはここに置いておく
char music_file[MAX_PATH]; //NewData.org

////以下はオルガーニャ曲データ構造体（フィルに含まれる項目）
typedef struct{
	long x;//位置
	unsigned char y;//音の高さ
	unsigned char length;//音の長さ
	unsigned char volume;//ヴォリューム
	unsigned char pan;//パン
}ORGANYANOTE;
typedef struct{
	unsigned short freq;//+α周波数(1000がDefault)
	unsigned char wave_no;//波形No
	unsigned char pipi;//☆
	unsigned short note_num;//音符の数
}ORGANYATRACK;
typedef struct{
	unsigned short wait;
	unsigned char line;
	unsigned char dot;
	long repeat_x;//リピート
	long end_x;//曲の終わり(リピートに戻る)
	ORGANYATRACK tdata[MAXTRACK];
}ORGANYADATA;


void OrgData::WriteMetadata(FILE* fp) {
	fwrite("OM3MD2", sizeof(char), 6, fp);

	fwrite(name, sizeof(char), 0x20, fp);
	fwrite(author, sizeof(char), 0x20, fp);

	memset(version, '\0', 0x21);
	snprintf(version, 0x21, "OrgMaker %s", VER_STRING);
	fwrite(version, sizeof(char), 0x20, fp);

	fwrite(comments.data(), sizeof(char), comments.size(), fp);
	fputc('\0', fp);

	fputc(openComments ? '\1' : '\0', fp);
}

void OrgData::WriteSegment(FILE* fp) {
	bool saveDefVal = false;
	for (int i = 0; i < MAXTRACK; i++) {
		if (def_volume[i] != 200) {
			saveDefVal = true;
			break;
		}
		if (def_pan[i] != 6) {
			saveDefVal = true;
			break;
		}
	}

	if (saveDefVal) {
		uint32_t len = MAXTRACK * 2;
		fwrite("DEFS", sizeof(char), 4, fp);
		fwrite(&len, sizeof(uint32_t), 1, fp);

		fwrite(def_volume, sizeof(unsigned char), MAXTRACK, fp);
		fwrite(def_pan, sizeof(unsigned char), MAXTRACK, fp);
	}
}


//そのトラックに使われている音符の数を検出
unsigned short OrgData::GetNoteNumber(char track, long x1, long x2)
{
	NOTELIST *np;
	unsigned short num = 0;
	np = info.tdata[track].note_list;
	if(x1 == -1 && x2 == -1){
		while(np != NULL){
			num++;
			np = np->to;
		}
		return num;
	}else{
		//範囲までとぶ
		while(np != NULL && np->x < x1){
			np = np->to;
		}
		if(np == NULL)return 0;
		//範囲を超えたら(最大Xが同じ物も検出)
		while(np != NULL && np->x <= x2){
			num++;
			np = np->to;
		}
		return num;
	}
}
//曲データを保存
BOOL OrgData::SaveMusicData(bool noMeta)
{
	ORGANYADATA org_data;
	NOTELIST *np;
	int i,j;
	//記録用曲情報の生成
	org_data.wait = info.wait;
	org_data.line = info.line;
	org_data.dot = info.dot;
	org_data.repeat_x = info.repeat_x;
	org_data.end_x = info.end_x;

	for(i = 0; i < MAXTRACK; i++){
		org_data.tdata[i].freq = info.tdata[i].freq;
		org_data.tdata[i].wave_no = info.tdata[i].wave_no;
		org_data.tdata[i].pipi = info.tdata[i].pipi;
		org_data.tdata[i].note_num = GetNoteNumber(i, -1, -1);
	}
	//｣｣｣｣｣｣｣｣｣｣｣｣｣｣｣セーブ
	FILE *fp;
	if((fp=fopen(music_file,"wb"))==NULL){
		//MessageBox(hWnd,"ファイルにアクセスできません","Error (Save)",MB_OK);	// 2014.10.19 D
		msgbox(hWnd,IDS_WARNING_ACCESS_FILE,IDS_ERROR_SAVE,MB_OK);	// 2014.10.19 A
		return(FALSE);
	}
	//パスワード
	j=2;
	for(i=MAXMELODY;i<MAXTRACK;i++){ // iT JUST KEEPS GETTING WORSE !! WHY WAS IT < 15
		if(org_data.tdata[i].wave_no>=12)j=3;	//ドラムの新しい音を使っていればVer.3
	}
	if (j == 2)fwrite("Org-02", sizeof(char), 6, fp);
	else fwrite("Org-03", sizeof(char), 6, fp);
	//曲情報の書き込み
	fwrite(&org_data, sizeof(ORGANYADATA), 1, fp);
	//音符の保存
	for(j = 0; j < MAXTRACK; j++){
		if(info.tdata[j].note_list == NULL)continue;
		np = info.tdata[j].note_list;//Ｘ座標
		for(i = 0; i < org_data.tdata[j].note_num; i++){
			fwrite(&np->x,      sizeof(long), 1, fp);
			np = np->to;
		}
		np = info.tdata[j].note_list;//Ｙ座標
		for(i = 0; i < org_data.tdata[j].note_num; i++){
			fwrite(&np->y,      sizeof(unsigned char), 1, fp);
			np = np->to;
		}
		np = info.tdata[j].note_list;//長さ
		for(i = 0; i < org_data.tdata[j].note_num; i++){
			fwrite(&np->length, sizeof(unsigned char), 1, fp);
			np = np->to;
		}
		np = info.tdata[j].note_list;//ボリューム
		for(i = 0; i < org_data.tdata[j].note_num; i++){
			fwrite(&np->volume, sizeof(unsigned char), 1, fp);
			np = np->to;
		}
		np = info.tdata[j].note_list;//パン
		for(i = 0; i < org_data.tdata[j].note_num; i++){
			fwrite(&np->pan,    sizeof(unsigned char), 1, fp);
			np = np->to;
		}
	}

	if (!noMeta) {
		WriteMetadata(fp);
		WriteSegment(fp);
	}

	fclose(fp);
	PutRecentFile(music_file);
//	MessageBox(hWnd,"保存しました","Message (Save)",MB_OK);
	//↓2014.05.06 A
	/*if (SaveWithInitVolFile != 0) {
		AutoSavePVIFile();
	}*/

	return TRUE;
}
//曲データを読み込み
extern char *dram_name[];

//ファイルがロード可能であれば0異常であれば1を返す。ﾃﾞｰﾀロードはされない。 2014.05.22
int OrgData::FileCheckBeforeLoad(char *checkfile)
{
	FILE *fp;
	char pass_check[6];
	char ver = 0;
	if ((fp = fopen(checkfile,"rb")) == NULL) {
		//MessageBox(hWnd,"ファイルにアクセスできません","Error (Load)",MB_OK);
		return 1;
	}

	fread(&pass_check[0], sizeof(char), 6, fp);
	if (!memcmp(pass_check, "Org-01", 6)) ver = 1;
	if (!memcmp(pass_check, "Org-02", 6)) ver = 2;
	if (!memcmp(pass_check, "Org-03", 6)) ver = 3;
	if (!ver) {
		fclose(fp);
		//MessageBox(hWnd,"このファイルは使えません","Error (Load)",MB_OK);
		return 1;
	}
	fclose(fp);

	return 0;
}

bool OrgData::ReadMetadata(FILE* fp) {
	memset(name, '\0', 0x21);
	memset(author, '\0', 0x21);
	memset(version, '\0', 0x21);
	comments.clear();

	char pass_check[6];
	size_t read = fread(&pass_check[0], sizeof(char), 6, fp);
	if (read == 6 && !memcmp(pass_check, "OM3MD", 5)) {
		int ver = pass_check[5] - '0';
		if (ver >= 1 && ver <= 2) {
			fread(name, sizeof(char), 0x20, fp);
			fread(author, sizeof(char), 0x20, fp);
			fread(version, sizeof(char), 0x20, fp);

			char ch;
			while (fread(&ch, 1, 1, fp) == 1 && ch != '\0') {
				comments += ch;
			}

			if (ver >= 2) {
				fread(&ch, 1, 1, fp);
				openComments = (ch == '\1');
			}

			return true;
		}
	}

	return false;
}

bool OrgData::ReadSegment(FILE *fp) {
	char pass_check[4];
	uint32_t len;
	size_t read = fread(&pass_check[0], sizeof(char), 4, fp);
	read += fread(&len, sizeof(uint32_t), 1, fp);

	if (read != 5) {
		return false;
	}

	if (!memcmp(pass_check, "DEFS", 4)) {
		if (len != MAXTRACK * 2) {
			goto skip;
		}

		fread(def_volume, sizeof(unsigned char), MAXTRACK, fp);
		fread(def_pan, sizeof(unsigned char), MAXTRACK, fp);

		return true;
    }

skip:
    // Skip bad or unknown segment, but keep reading
    fseek(fp, len, SEEK_CUR);
    return true;
}

BOOL OrgData::LoadMusicData(void)
{
	ORGANYADATA org_data;
	NOTELIST *np;
	int i,j;
	char pass_check[6];
	char ver = 0;
	bool cflag = false;

	//｣｣｣｣｣｣｣｣｣｣｣｣｣｣｣ロード
	FILE *fp;
	if((fp=fopen(music_file,"rb"))==NULL){
		//MessageBox(hWnd,"ファイルにアクセスできません","Error (Load)",MB_OK);	// 2014.10.19 D
		msgbox(hWnd,IDS_WARNING_ACCESS_FILE,IDS_ERROR_LOAD,MB_OK);	// 2014.10.19 A
		return(FALSE);
	}
	//パスワードチェック
	fread(&pass_check[0], sizeof(char), 6, fp);
	if(!memcmp(pass_check, "Org-01", 6)) ver = 1;
	if(!memcmp(pass_check, "Org-02", 6)) ver = 2;
	if(!memcmp(pass_check, "Org-03", 6)) ver = 3;
	if(!ver) {
		fclose(fp);
		//MessageBox(hWnd,"このファイルは使えません","Error (Load)",MB_OK);	// 2014.10.19 D
		msgbox(hWnd,IDS_ERROR_FILE,IDS_ERROR_LOAD,MB_OK);	// 2014.10.19 A
		return FALSE;
	}
//	for(i = 0; i < 4; i++){
//		if(pass[i] != pass_check[i]){
//			MessageBox(hWnd,"このファイルは使えません","Error (Load)",MB_OK);
//			fclose(fp);
//			return FALSE;
//		}
//	}
	//曲情報の読み込み
	fread(&org_data, sizeof(ORGANYADATA), 1, fp);

	//曲の情報を設定
	info.wait = org_data.wait;
	info.line = org_data.line;
	info.dot = org_data.dot;
	info.repeat_x = org_data.repeat_x;
	info.end_x = org_data.end_x;
	for(i = 0; i < MAXTRACK; i++){
		info.tdata[i].freq = org_data.tdata[i].freq;
		if( ver == 1 )info.tdata[i].pipi = 0;
		else info.tdata[i].pipi = org_data.tdata[i].pipi;
		info.tdata[i].wave_no = org_data.tdata[i].wave_no;
	}

	//音符のロード
	for(j = 0; j < MAXTRACK; j++){
		//最初の音符はfromがNULLとなる
		if(org_data.tdata[j].note_num == 0){
			info.tdata[j].note_list = NULL;
			continue;
		}
		if (org_data.tdata[j].note_num > ALLOCNOTE) {
			if (!cflag) {
				MessageBox(NULL, "Some tracks were truncated due to having too many events.", "Notice", MB_OK | MB_ICONASTERISK);
				cflag = true;
			}
		}
		//リストを作る
		np = info.tdata[j].note_p;
		info.tdata[j].note_list = info.tdata[j].note_p;
		np->from = NULL;
		np->to = (np + 1);
		np++;
		for(i = 1; i < org_data.tdata[j].note_num && i < ALLOCNOTE; i++){
			np->from = (np - 1);
			np->to = (np + 1);
			np++;
		}
		//最後の音符のtoはNULL
		np--;
		np->to = NULL;

		//内容を代入
		np = info.tdata[j].note_p;//Ｘ座標
		for(i = 0; i < org_data.tdata[j].note_num; i++){
			if (i >= ALLOCNOTE) { fseek(fp, sizeof(long), SEEK_CUR); continue; }
			fread(&np->x,      sizeof(long), 1, fp);
			np++;
		}
		np = info.tdata[j].note_p;//Ｙ座標
		for(i = 0; i < org_data.tdata[j].note_num; i++){
			if (i >= ALLOCNOTE) { fseek(fp, sizeof(unsigned char), SEEK_CUR); continue; }
			fread(&np->y,      sizeof(unsigned char), 1, fp);
			if (np->y >= 96) np->y = KEYDUMMY; // another fix
			np++;
		}
		np = info.tdata[j].note_p;//長さ
		for(i = 0; i < org_data.tdata[j].note_num; i++){
			if (i >= ALLOCNOTE) { fseek(fp, sizeof(unsigned char), SEEK_CUR); continue; }
			fread(&np->length, sizeof(unsigned char), 1, fp);
			if (np->length == 0) np->length = 1; // org corruption fix
			np++;
		}
		np = info.tdata[j].note_p;//ボリューム
		for(i = 0; i < org_data.tdata[j].note_num; i++){
			if (i >= ALLOCNOTE) { fseek(fp, sizeof(unsigned char), SEEK_CUR); continue; }
			fread(&np->volume, sizeof(unsigned char), 1, fp);
			np++;
		}
		np = info.tdata[j].note_p;//パン
		for(i = 0; i < org_data.tdata[j].note_num; i++){
			if (i >= ALLOCNOTE) { fseek(fp, sizeof(unsigned char), SEEK_CUR); continue; }
			fread(&np->pan,    sizeof(unsigned char), 1, fp);
			np++;
		}
	}

	// Read OM3MD segment first (name, author, comments, etc)
	ReadMetadata(fp);

    // Read custom segments
    while (ReadSegment(fp));

	fclose(fp);
	//データを有効に
	for(j = 0; j < MAXMELODY; j++)
		MakeOrganyaWave(j,info.tdata[j].wave_no, info.tdata[j].pipi);
	for(j = MAXMELODY; j < MAXTRACK; j++){
		i = info.tdata[j].wave_no;
		InitDramObject(i,j-MAXMELODY);
	}

	SetMutedTrack();
	//プレイヤーに表示
	char str[32];
	SetPlayPointer(0);//頭出し
	gClickedPos = 0;
	scr_data.SetHorzScroll(0);
	itoa(info.wait,str,10);
	/*SetDlgItemText(hDlgPlayer, IDE_VIEWWAIT, str);
	SetDlgItemText(hDlgPlayer,IDE_VIEWMEAS,"0");
	SetDlgItemText(hDlgPlayer,IDE_VIEWXPOS,"0");*/

	scr_data.ChangeHorizontalRange(info.end_x);
	//MakeMusicParts(info.line,info.dot);//パーツを生成
	//MakePanParts(info.line,info.dot);
	PutRecentFile(music_file);
	//↓2014.05.06 A
	/*if (SaveWithInitVolFile != 0) {
		AutoLoadPVIFile();
	}*/

	if (openComments) {
		PostMessage(hWnd, WM_COMMAND, MAKEWPARAM(ID_SONG_COMMENTS, 0), 0);
	}

	return TRUE;
}

void OrgData::SortNotes()
{
	NOTELIST *pntl,*pNtls,*np;
	ORGANYADATA org_data;
	int i,j;

	org_data.wait = info.wait;
	org_data.line = info.line;
	org_data.dot = info.dot;
	org_data.repeat_x = info.repeat_x;
	org_data.end_x = info.end_x;

	for(i = 0; i < MAXTRACK; i++){
		org_data.tdata[i].freq = info.tdata[i].freq;
		org_data.tdata[i].wave_no = info.tdata[i].wave_no;
		org_data.tdata[i].pipi = info.tdata[i].pipi;
		org_data.tdata[i].note_num = GetNoteNumber(i, -1, -1);
	}

	pNtls = new NOTELIST[ALLOCNOTE]; //退避用
	
	for(j = 0; j < MAXTRACK; j++){
		if(info.tdata[j].note_list == NULL)continue;
		pntl = pNtls;
		np = info.tdata[j].note_list;//音符の先頭
		for(i = 0; i < org_data.tdata[j].note_num; i++){
			pNtls[i].x = np->x;
			pNtls[i].y = np->y;
			pNtls[i].pan = np->pan;
			pNtls[i].volume = np->volume;
			pNtls[i].length = np->length;
			np = np->to;
		}
		//リストを作る
		if(true){
			np = info.tdata[j].note_p; //領域の先頭
			info.tdata[j].note_list = info.tdata[j].note_p;
			np->from = NULL;
			np->to = (np + 1);
			np++;
			for(i = 1; i < org_data.tdata[j].note_num; i++){
				np->from = (np - 1);
				np->to = (np + 1);
				np++;
			}
			//最後の音符のtoはNULL
			np--;
			np->to = NULL;
			np = info.tdata[j].note_p;//Ｘ座標
			for(i = 0; i < org_data.tdata[j].note_num; i++){
				np->x = pNtls[i].x;
				np->y = pNtls[i].y;
				np->length = pNtls[i].length;
				np->pan = pNtls[i].pan;
				np->volume = pNtls[i].volume;
				np++;
			}
		}else{ //実験的にサカシにする
			np = info.tdata[j].note_p+4095; //領域の先頭
			info.tdata[j].note_list = info.tdata[j].note_p;
			np->from = NULL;
			np->to = (np - 1);
			np--;
			for(i = 1; i < org_data.tdata[j].note_num; i++){
				np->from = (np + 1);
				np->to = (np - 1);
				np--;
			}
			//最後の音符のtoはNULL
			np++;
			np->to = NULL;
			np = info.tdata[j].note_p;//Ｘ座標
			for(i = 0; i < org_data.tdata[j].note_num; i++){
				np->x = pNtls[i].x;
				np->y = pNtls[i].y;
				np->length = pNtls[i].length;
				np->pan = pNtls[i].pan;
				np->volume = pNtls[i].volume;
				np++;
			}

		}
	}	
	delete [] pNtls;	// 2014.10.18 解放を追加した。
	//プレイヤーに表示
	char str[32];
	SetPlayPointer(0);//頭出し
	gClickedPos = 0;
	scr_data.SetHorzScroll(0);
	itoa(info.wait,str,10);
	/*SetDlgItemText(hDlgPlayer, IDE_VIEWWAIT, str);
	SetDlgItemText(hDlgPlayer,IDE_VIEWMEAS,"0");
	SetDlgItemText(hDlgPlayer,IDE_VIEWXPOS,"0");*/

	//MakeMusicParts(info.line,info.dot);//パーツを生成
	//MakePanParts(info.line,info.dot);

}
