#include "raymob.h"
#include "raymath.h"
#include "rlgl.h"
#include <vector>
#include <cmath>
#include <cstdlib>

struct Pt { Vector3 p, v; Color c; float s, l, ml; };
struct Sw { Vector3 p; float r, mr, l; Color c; };
struct Ws { Vector3 p, v; bool on; float l; };
enum St { IDLE, MOVE, ATK, BLK, SLAM, FIN, STUN, KO };
struct Hero { const char* name; const char* finName; bool fem; float spd, dmg; Color c1, c2, hair; };
struct Wr { Vector3 p, v; float a, hp, mhp, en, t, an, fl, spd, dmg; bool hr, ip, fem; St st; Color c1, c2, hair; };

static float Cl(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }

Sound MakeSnd(float freq, float dur, int type) {
    int sr = 22050, n = (int)(sr * dur);
    short* d = (short*)malloc(n * sizeof(short));
    for (int i = 0; i < n; i++) {
        float t = (float)i / sr, env = 1.0f - (float)i / n;
        float f = (type == 1) ? freq * (1.0f - 0.7f * t / dur) : (type == 2 ? freq + 400.0f * t : freq);
        float s = sinf(2.0f * PI * f * t);
        if (type == 1) s += ((GetRandomValue(-100, 100) / 100.0f) * 0.6f);
        d[i] = (short)(Cl(s * env * env, -1.0f, 1.0f) * 20000.0f);
    }
    Wave w = {(unsigned int)n, (unsigned int)sr, 16, 1, d};
    Sound snd = LoadSoundFromWave(w); free(d); return snd;
}

void DrawArena(float t, float fl) {
    float h = 6.2f, y = 1.0f;
    DrawCube({0, 0.42f, 0}, h*2.1f, 0.84f, h*2.1f, {20, 28, 52, 255});
    DrawCube({0, 0.50f, 0}, h*2.14f, 0.16f, h*2.14f, {215, 165, 35, 255});
    DrawCube({0, y-0.06f, 0}, h*2.0f, 0.12f, h*2.0f, {230, 234, 242, 255});
    DrawCylinder({0, y+0.02f, 0}, 2.2f, 2.2f, 0.02f, 28, {25, 45, 95, 255});
    DrawCylinder({0, y+0.05f, 0}, 1.5f, 1.5f, 0.02f, 28, {200, 35, 45, 255});
    DrawCylinder({0, y+0.08f, 0}, 0.9f, 0.9f, 0.02f, 28, {240, 190, 40, 255});
    Vector3 cr[4] = {{-h,y,-h}, {h,y,-h}, {h,y,h}, {-h,y,h}};
    Color rc[3] = {{220,45,55,255}, {245,245,250,255}, {35,110,235,255}};
    for (int i = 0; i < 4; i++) {
        DrawCylinder({cr[i].x, y+0.9f, cr[i].z}, 0.16f, 0.16f, 2.0f, 10, {180,190,205,255});
        for (int r = 0; r < 3; r++) {
            float ry = y + 0.55f + r*0.45f;
            DrawCylinderEx({cr[i].x, ry, cr[i].z}, {cr[(i+1)%4].x, ry, cr[(i+1)%4].z}, 0.045f, 0.045f, 8, rc[r]);
        }
    }
    DrawPlane({0,-0.05f,0}, {50,50}, {12,14,24,255});
    DrawCube({0,5,-16.5f}, 11, 6, 0.5f, {15,20,35,255});
    DrawCube({0,5,-16.1f}, 9.8f, 4.8f, 0.12f, {40, 120, (unsigned char)(160+75*sinf(t*3)), 255});
    for (int z = -12; z <= 12; z += 2) for (int x = -14; x <= 14; x += 2) {
        if (fabsf((float)x) < 8.5f && fabsf((float)z) < 8.5f) continue;
        float b = 0.25f * fabsf(sinf(t*4.5f + x*0.7f + z*0.5f));
        DrawCube({(float)x, 0.65f+b, (float)z}, 0.6f, 1.1f, 0.6f, (x+z)%2==0 ? Color{200,50,60,255} : Color{40,110,220,255});
        DrawSphere({(float)x, 1.50f+b, (float)z}, 0.24f, {210,175,145,255});
    }
    rlDisableDepthMask();
    float sw = sinf(t*1.1f)*2.5f; unsigned char ba = (unsigned char)(26+fl*45);
    DrawCylinderEx({-8,14,-8}, {sw,1,0}, 0.3f, 3.8f, 12, {80,180,255,ba});
    DrawCylinderEx({ 8,14,-8}, {-sw,1,0}, 0.3f, 3.8f, 12, {255,190,80,ba});
    rlEnableDepthMask();
}

void DrawWr(const Wr& w, float t) {
    rlPushMatrix(); rlTranslatef(w.p.x, w.p.y, w.p.z); rlRotatef(w.a*RAD2DEG, 0, 1, 0);
    float leg=0, ra=-25, la=-25, ln=0, by=0;
    if (w.st==IDLE) { by=0.05f*sinf(w.an*5); ra=-35+8*sinf(w.an*5); }
    else if (w.st==MOVE) { leg=38*sinf(w.an*11); ra=-30-30*sinf(w.an*11); la=-30+30*sinf(w.an*11); }
    else if (w.st==ATK) { float q=1-w.t/0.35f; ra=-95*sinf(q*PI); ln=18*sinf(q*PI); }
    else if (w.st==BLK) { ra=-75; la=-75; ln=-10; }
    else if (w.st==SLAM) { ra=-140; la=-140; ln=25; }
    else if (w.st==FIN) { ra=-160; la=-160; ln=35*sinf(t*20); }
    else if (w.st==STUN) { ln=-28; ra=20; la=20; }
    else if (w.st==KO) { rlTranslatef(0,0.25f,0); rlRotatef(-90,1,0,0); }
    Color sk=w.fl>0?WHITE:Color{230,185,145,255}, g1=w.fl>0?RED:w.c1, g2=w.fl>0?ORANGE:w.c2;
    float tw = w.fem ? 0.66f : 0.84f, aw = w.fem ? 0.19f : 0.24f;
    rlTranslatef(0, by, 0);
    for (int s=-1; s<=1; s+=2) {
        rlPushMatrix(); rlTranslatef(s*(w.fem?0.18f:0.22f),0.75f,0); rlRotatef(s*leg,1,0,0);
        DrawCube({0,-0.35f,0}, 0.25f,0.70f,0.25f, sk); DrawCube({0,-0.64f,0.05f}, 0.29f,0.26f,0.36f, g2);
        rlPopMatrix();
    }
    rlPushMatrix(); rlTranslatef(0,0.85f,0); rlRotatef(ln,1,0,0);
    DrawCube({0,0.05f,0}, tw*0.86f,0.30f,0.42f, g1); DrawCube({0,0.24f,0}, tw*0.92f,0.10f,0.46f, {245,200,45,255});
    DrawCube({0,0.60f,0}, tw,0.58f,0.44f, w.fem ? g1 : sk);
    DrawSphere({-tw*0.56f,0.82f,0},0.20f,g1); DrawSphere({tw*0.56f,0.82f,0},0.20f,g1);
    DrawSphere({0,1.18f,0},0.25f,sk); DrawCylinder({0,1.27f,0},0.26f,0.26f,0.11f,14,g1);
    if (w.fem) DrawCube({0,1.08f,-0.25f}, 0.22f,0.52f,0.16f, w.hair);
    DrawSphere({-0.09f,1.18f,0.23f},0.042f,w.ip?SKYBLUE:RED); DrawSphere({0.09f,1.18f,0.23f},0.042f,w.ip?SKYBLUE:RED);
    for (int s=-1; s<=1; s+=2) {
        rlPushMatrix(); rlTranslatef(s*(tw*0.64f),0.78f,0); rlRotatef(s<0?la:ra,1,0,0);
        DrawCube({0,-0.32f,0},aw,0.64f,aw,sk); DrawSphere({0,-0.66f,0},0.15f,g2);
        rlPopMatrix();
    }
    if (w.st==BLK) { rlDisableDepthMask(); DrawSphere({0,0.55f,0.35f},0.95f,{80,200,255,65}); rlEnableDepthMask(); }
    rlPopMatrix();
    if (w.en>=100 && w.st!=KO) { rlDisableDepthMask(); float ar=0.85f+0.12f*sinf(t*8); DrawCylinder({0,0.08f,0},ar,ar*0.4f,1.6f,14,w.ip?Color{255,215,0,55}:Color{255,40,40,55}); rlEnableDepthMask(); }
    rlPopMatrix();
}

int main() {
    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(0, 0, "3D Wrestling Championship");
    InitAudioDevice();
    SetTargetFPS(60);

    Sound sHit = MakeSnd(140, 0.14f, 1), sBoom = MakeSnd(75, 0.45f, 1), sWave = MakeSnd(520, 0.22f, 2), sBell = MakeSnd(880, 0.55f, 0);
    const char* bgFile = "Screenshot_2026-12-05-12-34-34-839_com.google.android.googlequicksearchbox-edit.jpg";
    Texture2D bg = FileExists(bgFile) ? LoadTexture(bgFile) : Texture2D{0};

    Hero roster[4] = {
        {"TITAN",    "THUNDER BOMB", false, 5.2f, 12.0f, {25,115,240,255}, {240,190,35,255}, {40,30,20,255}},
        {"VIPER",    "VIPER CUTTER", false, 6.2f, 10.5f, {30,210,95,255},  {25,25,30,255},   {20,20,20,255}},
        {"VALKYRIE", "ROYAL SPEAR",  true,  6.0f, 11.0f, {220,35,75,255},  {245,205,50,255}, {235,190,65,255}},
        {"NOVA",     "STARLIGHT",    true,  6.6f, 10.0f, {165,55,235,255}, {40,220,245,255}, {210,70,220,255}}
    };

    std::vector<Pt> pts; std::vector<Sw> sws; std::vector<Ws> shots;
    auto Burst = [&](Vector3 o, Color c, int n, float sp) {
        for (int i=0; i<n; i++) {
            float a=(float)GetRandomValue(0,360)*DEG2RAD, s=sp*(GetRandomValue(40,120)/100.0f);
            pts.push_back({o,{cosf(a)*s,GetRandomValue(20,90)/10.0f,sinf(a)*s},c,GetRandomValue(8,22)/100.0f,0.55f,0.55f});
        }
    };

    Wr p={}, e={}; float s1=0, s2=0, ai=1.2f, shk=0, cine=0, fl=0, cmbT=0;
    int cmb=0, wins=0, selIdx=0, oppIdx=1; bool inMenu=true, over=false, won=false;

    auto StartMatch = [&](int pi) {
        selIdx = pi; oppIdx = (pi + GetRandomValue(1, 3)) % 4;
        Hero& hp = roster[selIdx]; Hero& he = roster[oppIdx];
        p={{-2.5f,1,0},{0,0,0},PI/2,100,100,35,0,0,0,hp.spd,hp.dmg,false,true,hp.fem,IDLE,hp.c1,hp.c2,hp.hair};
        e={{ 2.5f,1,0},{0,0,0},-PI/2,120,120,0,0,0,0,he.spd*0.7f,he.dmg*0.8f,false,false,he.fem,IDLE,he.c1,he.c2,he.hair};
        pts.clear(); sws.clear(); shots.clear(); s1=s2=shk=cine=fl=cmbT=0; cmb=0; ai=1.2f; over=won=false; inMenu=false;
        PlaySound(sBell);
    };

    Camera3D cam = {{0,5,9},{0,2,0},{0,1,0},45,CAMERA_PERSPECTIVE};

    while (!WindowShouldClose()) {
        float dt = Cl(GetFrameTime(), 0.001f, 0.05f), t = (float)GetTime();
        float sw = (float)GetScreenWidth(), sh = (float)GetScreenHeight(), sc = Cl(sh/720.0f, 0.75f, 1.6f);
        std::vector<Vector2> tp; for (int i=0; i<GetTouchPointCount(); i++) tp.push_back(GetTouchPosition(i));
        if (tp.empty() && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) tp.push_back(GetMousePosition());

        if (inMenu) {
            BeginDrawing();
            ClearBackground({10, 12, 26, 255});
            if (bg.id > 0) DrawTexturePro(bg, {0,0,(float)bg.width,(float)bg.height}, {0,0,sw,sh}, {0,0}, 0, {255,255,255,140});
            const char* ttl = "CHOOSE YOUR WRESTLER"; int tfs = (int)(34*sc);
            DrawText(ttl, (int)(sw*0.5f - MeasureText(ttl, tfs)*0.5f), (int)(36*sc), tfs, GOLD);
            float cw = sw*0.20f, ch = sh*0.56f, gap = sw*0.03f, sx = (sw - (cw*4 + gap*3))*0.5f, sy = sh*0.20f;
            for (int i=0; i<4; i++) {
                Rectangle card = {sx + i*(cw+gap), sy, cw, ch};
                DrawRectangleRounded(card, 0.12f, 8, {20, 24, 44, 215});
                DrawRectangleRoundedLines(card, 0.12f, 8, 3, roster[i].c1);
                DrawCircle((int)(card.x+cw*0.5f), (int)(card.y+ch*0.26f), 34*sc, roster[i].c1);
                int nfs = (int)(22*sc); DrawText(roster[i].name, (int)(card.x+cw*0.5f-MeasureText(roster[i].name,nfs)*0.5f), (int)(card.y+ch*0.50f), nfs, WHITE);
                const char* g = roster[i].fem ? "FEMALE" : "MALE"; int gfs = (int)(15*sc);
                DrawText(g, (int)(card.x+cw*0.5f-MeasureText(g,gfs)*0.5f), (int)(card.y+ch*0.62f), gfs, roster[i].c2);
                int ffs = (int)(13*sc); DrawText(roster[i].finName, (int)(card.x+cw*0.5f-MeasureText(roster[i].finName,ffs)*0.5f), (int)(card.y+ch*0.76f), ffs, GOLD);
                for (auto& pt : tp) if (CheckCollisionPointRec(pt, card)) { StartMatch(i); break; }
            }
            EndDrawing();
            continue;
        }

        if (tp.empty() && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) tp.push_back(GetMousePosition());
        Vector2 jC={125*sc,sh-125*sc}, jK=jC; float jR=75*sc, bR=42*sc;
        Vector2 bA={sw-95*sc,sh-105*sc}, bB={sw-210*sc,sh-85*sc}, b1={sw-195*sc,sh-195*sc}, b2={sw-90*sc,sh-220*sc}, bF={sw-295*sc,sh-165*sc};
        Vector2 mv={0,0}; bool pA=IsKeyPressed(KEY_J), pB=IsKeyDown(KEY_K), p1=IsKeyPressed(KEY_L), p2=IsKeyPressed(KEY_U), pF=IsKeyPressed(KEY_SPACE);
        if (IsKeyDown(KEY_W)) mv.y-=1; if (IsKeyDown(KEY_S)) mv.y+=1; if (IsKeyDown(KEY_A)) mv.x-=1; if (IsKeyDown(KEY_D)) mv.x+=1;
        for (auto& pt : tp) {
            if (Vector2Distance(pt, jC) <= jR*1.7f) {
                Vector2 d=Vector2Subtract(pt, jC); if (Vector2Length(d)>jR) d=Vector2Scale(Vector2Normalize(d),jR);
                jK=Vector2Add(jC,d); mv={d.x/jR, d.y/jR};
            }
            if (CheckCollisionPointCircle(pt,bA,bR)) pA=true; if (CheckCollisionPointCircle(pt,bB,bR)) pB=true;
            if (CheckCollisionPointCircle(pt,b1,bR)) p1=true; if (CheckCollisionPointCircle(pt,b2,bR)) p2=true;
            if (CheckCollisionPointCircle(pt,bF,bR*1.15f)) pF=true;
        }
        Rectangle rst = {sw*0.5f-130*sc, sh*0.58f, 260*sc, 68*sc};
        if (over) for (auto& pt : tp) if (CheckCollisionPointRec(pt, rst)) { inMenu = true; break; }
        s1=fmaxf(0,s1-dt); s2=fmaxf(0,s2-dt); ai=fmaxf(0,ai-dt); shk=fmaxf(0,shk-dt*2.5f); fl=fmaxf(0,fl-dt*2); cine=fmaxf(0,cine-dt);
        if (cmbT>0) { cmbT-=dt; if (cmbT<=0) cmb=0; }

        if (!over) {
            p.an+=dt; e.an+=dt; if (p.fl>0) p.fl-=dt; if (e.fl>0) e.fl-=dt;
            if (p.st==IDLE||p.st==MOVE||p.st==BLK) {
                if (pF && p.en>=100) { p.st=FIN; p.t=0.85f; p.hr=false; p.en=0; cine=0.85f; fl=1; PlaySound(sWave); Burst({p.p.x,p.p.y+1,p.p.z},GOLD,30,7.5f); }
                else if (p1 && s1<=0 && p.en>=25) { p.st=SLAM; p.t=0.65f; p.hr=false; p.en-=25; s1=3.5f; Vector3 d=Vector3Normalize(Vector3Subtract(e.p,p.p)); p.v={d.x*8,9.5f,d.z*8}; }
                else if (p2 && s2<=0 && p.en>=20) { p.en-=20; s2=2.5f; p.st=ATK; p.t=0.28f; p.hr=true; Vector3 d=Vector3Normalize(Vector3Subtract(e.p,p.p)); p.a=atan2f(d.x,d.z); shots.push_back({{p.p.x,2,p.p.z},Vector3Scale(d,14),true,1.5f}); PlaySound(sWave); Burst({p.p.x,2,p.p.z},SKYBLUE,15,5); }
                else if (pA) { p.st=ATK; p.t=0.35f; p.hr=false; } else if (pB) p.st=BLK;
                else if (Vector2Length(mv)>0.15f) { p.st=MOVE; p.p.x+=mv.x*p.spd*dt; p.p.z+=mv.y*p.spd*dt; p.a=atan2f(mv.x,mv.y); } else p.st=IDLE;
            } else {
                p.t-=dt;
                if (p.st==ATK && !p.hr && p.t<0.20f) {
                    p.hr=true;
                    if (Vector3Distance(p.p,e.p)<2.3f) {
                        bool bk=(e.st==BLK); e.hp=fmaxf(0,e.hp-(bk?3.0f:p.dmg)); e.fl=0.15f; p.en=fminf(100,p.en+15); PlaySound(sHit);
                        if (!bk) { e.st=STUN; e.t=0.28f; shk=0.25f; cmb++; cmbT=2; e.p=Vector3Add(e.p,Vector3Scale(Vector3Normalize(Vector3Subtract(e.p,p.p)),0.45f)); Burst({e.p.x,2,e.p.z},ORANGE,18,6); }
                    }
                } else if (p.st==SLAM) {
                    p.v.y-=26*dt; p.p=Vector3Add(p.p,Vector3Scale(p.v,dt));
                    if (p.p.y<=1) { p.p.y=1; p.v={0,0,0}; if (!p.hr) { p.hr=true; shk=0.55f; PlaySound(sBoom); sws.push_back({{p.p.x,1.08f,p.p.z},0.4f,4.5f,0.45f,SKYBLUE}); Burst({p.p.x,1.2f,p.p.z},SKYBLUE,35,8.5f); if (Vector3Distance(p.p,e.p)<3.8f) { e.hp=fmaxf(0,e.hp-22); e.fl=0.25f; e.st=STUN; e.t=0.55f; cmb++; cmbT=2; } } p.st=IDLE; }
                } else if (p.st==FIN) {
                    Vector3 d=Vector3Normalize(Vector3Subtract(e.p,p.p)); p.a=atan2f(d.x,d.z);
                    if (p.t>0.35f) { p.p=Vector3Add(p.p,Vector3Scale(d,10*dt)); p.p.y=1+sinf((0.85f-p.t)*6)*1.8f; }
                    else if (!p.hr) { p.hr=true; p.p.y=1; shk=1; fl=1; PlaySound(sBoom); sws.push_back({{e.p.x,1.08f,e.p.z},0.5f,6.8f,0.65f,GOLD}); Burst({e.p.x,1.6f,e.p.z},GOLD,65,11); if (Vector3Distance(p.p,e.p)<4.5f) { e.hp=fmaxf(0,e.hp-48); e.fl=0.4f; e.st=STUN; e.t=0.8f; cmb+=3; cmbT=2.5f; } }
                    if (p.t<=0) { p.p.y=1; p.st=IDLE; }
                } else if (p.t<=0) p.st=IDLE;
            }
            if (e.st==IDLE||e.st==MOVE||e.st==BLK) {
                Vector3 tv=Vector3Subtract(p.p,e.p); float dst=Vector3Length(tv); Vector3 d=dst>0.01f?Vector3Scale(tv,1/dst):Vector3{0,0,1}; e.a=atan2f(d.x,d.z);
                if (dst>1.85f) { e.st=MOVE; e.p=Vector3Add(e.p,Vector3Scale(d,e.spd*dt)); }
                else if (ai<=0) {
                    int r=GetRandomValue(0,100);
                    if (r<20) { e.st=BLK; e.t=0.6f; ai=1; }
                    else if (r<40 && e.en>=30) { e.en-=30; e.st=SLAM; e.t=0.65f; e.hr=false; e.v={d.x*5,8.5f,d.z*5}; ai=2; }
                    else { e.st=ATK; e.t=0.42f; e.hr=false; ai=1.15f; }
                } else e.st=IDLE;
            } else {
                e.t-=dt;
                if (e.st==ATK && !e.hr && e.t<0.22f) {
                    e.hr=true;
                    if (Vector3Distance(p.p,e.p)<2.2f) { bool bk=(p.st==BLK); p.hp=fmaxf(0,p.hp-(bk?2.5f:e.dmg)); p.fl=0.15f; e.en=fminf(100,e.en+18); PlaySound(sHit); if (!bk) { p.st=STUN; p.t=0.25f; shk=0.25f; Burst({p.p.x,2,p.p.z},RED,15,5.5f); } else { p.en=fminf(100,p.en+10); Burst({p.p.x,2,p.p.z},SKYBLUE,10,4); } }
                } else if (e.st==SLAM) {
                    e.v.y-=26*dt; e.p=Vector3Add(e.p,Vector3Scale(e.v,dt));
                    if (e.p.y<=1) { e.p.y=1; e.v={0,0,0}; if (!e.hr) { e.hr=true; shk=0.45f; PlaySound(sBoom); sws.push_back({{e.p.x,1.08f,e.p.z},0.3f,3.8f,0.4f,RED}); Burst({e.p.x,1.2f,e.p.z},RED,25,7); if (Vector3Distance(p.p,e.p)<3.4f) { p.hp=fmaxf(0,p.hp-(p.st==BLK?6:16)); p.fl=0.2f; } } e.st=IDLE; }
                } else if (e.t<=0) e.st=IDLE;
            }
            p.p.x=Cl(p.p.x,-5.5f,5.5f); p.p.z=Cl(p.p.z,-5.5f,5.5f); e.p.x=Cl(e.p.x,-5.5f,5.5f); e.p.z=Cl(e.p.z,-5.5f,5.5f);
            p.en=fminf(100,p.en+3.5f*dt);
            if (e.hp<=0) { e.st=KO; over=true; won=true; wins++; PlaySound(sBell); } else if (p.hp<=0) { p.st=KO; over=true; won=false; PlaySound(sBell); }
        }
        for (auto& s : shots) if (s.on) { s.l-=dt; s.p=Vector3Add(s.p,Vector3Scale(s.v,dt)); if (s.l<=0) s.on=false; if (Vector3Distance(s.p,{e.p.x,2,e.p.z})<1.3f) { s.on=false; e.hp=fmaxf(0,e.hp-15); e.fl=0.2f; e.st=STUN; e.t=0.35f; shk=0.35f; cmb++; cmbT=2; PlaySound(sHit); Burst(s.p,SKYBLUE,25,7); } }
        for (int i=(int)pts.size()-1; i>=0; i--) { pts[i].l-=dt; pts[i].v.y-=15*dt; pts[i].p=Vector3Add(pts[i].p,Vector3Scale(pts[i].v,dt)); if (pts[i].l<=0) pts.erase(pts.begin()+i); }
        for (int i=(int)sws.size()-1; i>=0; i--) { sws[i].l-=dt; sws[i].r+=(sws[i].mr-sws[i].r)*8*dt; if (sws[i].l<=0) sws.erase(sws.begin()+i); }

        Vector3 mid=Vector3Scale(Vector3Add(p.p,e.p),0.5f);
        float cd=cine>0?5.6f:Cl(7.8f+Vector3Distance(p.p,e.p)*0.5f,7.8f,12.2f);
        Vector3 sk={shk*GetRandomValue(-100,100)/350.0f, shk*GetRandomValue(-100,100)/350.0f, 0};
        cam.target=Vector3Add({mid.x,2,mid.z},sk); cam.position=Vector3Add({mid.x*0.7f, cine>0?3.5f:5.2f, mid.z+cd},sk);

        BeginDrawing();
        ClearBackground({8,10,22,255});
        BeginMode3D(cam);
            rlMatrixMode(RL_PROJECTION); rlLoadIdentity();
            double tpP=0.5*tan(cam.fovy*0.5*DEG2RAD), rtP=tpP*(sw/sh);
            rlFrustum(-rtP, rtP, -tpP, tpP, 0.5, 120.0);
            rlMatrixMode(RL_MODELVIEW);
            DrawArena(t, fl); DrawWr(p, t); DrawWr(e, t);
            for (auto& s : shots) if (s.on) DrawSphere(s.p, 0.42f, SKYBLUE);
            for (auto& w : sws) { Color c=w.c; c.a=(unsigned char)(200*Cl(w.l/0.5f,0,1)); DrawCylinderWires(w.p,w.r,w.r,0.08f,24,c); }
            for (auto& pt : pts) { Color c=pt.c; c.a=(unsigned char)(255*Cl(pt.l/pt.ml,0,1)); DrawSphere(pt.p,pt.s,c); }
        EndMode3D();

        if (fl>0.05f) DrawRectangle(0,0,(int)sw,(int)sh,{255,240,180,(unsigned char)(fl*90)});
        float bw=sw*0.36f, bh=22*sc, ty=24*sc, ex=sw-24*sc-bw;
        DrawText(TextFormat("%s (WINS: %d)",roster[selIdx].name,wins),(int)(24*sc),(int)(ty-20*sc),(int)(18*sc),SKYBLUE);
        DrawRectangle((int)(24*sc),(int)ty,(int)bw,(int)bh,{30,35,50,220});
        DrawRectangle((int)(24*sc),(int)ty,(int)(bw*(p.hp/p.mhp)),(int)bh,p.hp>35?GREEN:RED);
        DrawRectangle((int)(24*sc),(int)(ty+bh+8*sc),(int)(bw*(p.en/100.0f)),(int)(12*sc),p.en>=100?GOLD:Color{0,200,255,255});
        DrawText(roster[oppIdx].name,(int)ex,(int)(ty-20*sc),(int)(18*sc),RED);
        DrawRectangle((int)ex,(int)ty,(int)bw,(int)bh,{30,35,50,220});
        DrawRectangle((int)ex,(int)ty,(int)(bw*(e.hp/e.mhp)),(int)bh,{220,45,55,255});
        if (cmb>1) { const char* ct=TextFormat("COMBO x%d!",cmb); int fs=(int)(26*sc); DrawText(ct,(int)(sw*0.5f-MeasureText(ct,fs)*0.5f),(int)(65*sc),fs,GOLD); }
        DrawCircleV(jC,jR,{255,255,255,35}); DrawCircleV(jK,30*sc,{100,190,255,180});
        auto Btn=[&](Vector2 c,float r,Color col,const char* lb){ DrawCircleV(c,r,col); DrawCircleLines((int)c.x,(int)c.y,r,WHITE); int fs=(int)(16*sc); DrawText(lb,(int)(c.x-MeasureText(lb,fs)*0.5f),(int)(c.y-fs*0.5f),fs,WHITE); };
        Btn(bA,bR,{220,50,50,175},"HIT"); Btn(bB,bR,{50,120,220,175},"BLOCK");
        Btn(b1,bR,s1<=0?Color{230,150,20,195}:Color{80,80,90,140},"SLAM");
        Btn(b2,bR,s2<=0?Color{20,180,220,195}:Color{80,80,90,140},"WAVE");
        if (p.en>=100) Btn(bF,bR*1.15f,{255,195,0,230},"FINISH!");
        if (over) {
            DrawRectangle(0,0,(int)sw,(int)sh,{0,0,0,160});
            const char* m=won?"CHAMPION! YOU WIN!":"KNOCKOUT! YOU LOSE!"; int fs=(int)(40*sc);
            DrawText(m,(int)(sw*0.5f-MeasureText(m,fs)*0.5f),(int)(sh*0.38f),fs,won?GOLD:RED);
            DrawRectangleRounded(rst,0.3f,8,{35,140,240,240}); int rfs=(int)(24*sc);
            DrawText("SELECT HERO",(int)(sw*0.5f-MeasureText("SELECT HERO",rfs)*0.5f),(int)(rst.y+20*sc),rfs,WHITE);
        }
        EndDrawing();
    }
    if (bg.id > 0) UnloadTexture(bg);
    UnloadSound(sHit); UnloadSound(sBoom); UnloadSound(sWave); UnloadSound(sBell);
    CloseAudioDevice(); CloseWindow(); return 0;
}
