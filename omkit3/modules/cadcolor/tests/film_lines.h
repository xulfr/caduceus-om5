/* Made by "node tests/film_test.cjs lines": a film as LookLab packs it, the tables under sliders alone (LookLab's own curves), recipes
 * and the CRC-32 of the tables LookLab makes of each. Read by test_film.c and tests/film_test.cjs */
static const char film_line[] =
    "# Film Made up: 6fc=KN>Zi/Z6)iJ27w/q0%g:q3.!YhbEQR>H7F:Zv[z>zWaYYa&G%m68{w*5gPRb@:5&CXD{w!N.#ENU%l{:J%l{F8%l{6T%l{41%l{2H%ki!N{UBVQBb&(Fd[z#kYc7n+s{p^"
    "OyGZ.zx}MkAhkcZLwTn!i=&ER0eO!6qxAe6x-JlFHyFuUl2MKo9>L$2UZYi^7=&rFm=&rFmKn<Z!\?tI+crofoiGDQI)xF0[3=<K1SWxfBiyG.e#evzPp8y#UbyG+CBxE<]IVEVzlJt-1Lu[r(i%m="
    "\?*%m=.f%m=O$%m=Ob%m=NU@@h]]Y7%S(qBDg8^:kupFONP}kO*Z=v6#>Z7fYpG04+CbW9+JF.PMclW9}xc0(nDltgQ9-g%@9fu&%aXT.Ra>tfwF4v-2@\?ec4j30b8uJ0IB9A4gJ:+8z(cPRJ0ADR"
    "Kzj@NRw(X^]{JYx@%JZLZK&wJ$Z-v<[.RlLb->\?bg(if![8yf[i^*)>$21yS/W={@V3}4Ylxuu001hx@15Y9000c^%agi213=.%0+xWmnF*BE]ncO^<{aCb@%shQ42\?s\?+nBK=Mnk@Lem&=8sq%"
    "EC0Z/nCJ@Zz%==p}-2]Tz>K!A:38w9C^d58Q@)h}dk0WEJ5HYFPNx+S(ZUkY{Fl&I#xE1hg%0R3Tbd4<Dm<SxfP3&>!K/BL[.015&90t4Bd}4ezK@yCm/@XovA\?#9MIpW\?:F%lP!I6z#tAFa]RN&"
    "VF7a%k:!703*$$ZYn(:@@.-<aohwR[bKNg%dPF<0q(*0%nR"
    "M";
static const char stock_line[] =
    "# Film Stock: ILp.#A*8KuMP=ppwc6sy002aY002aY4%^%JkMuJsGB!av7bbZC1yIh!0BL(+0rr5#[4XtW[4O!#ZQ%vt)^xLD(:(w)U2NFij5NOfTY=<0ysX927pj9To-RClt4\?NS3L({%WwGxH"
    "xBK}S0BSfw-G<-^E$dI000000000000000000000000000207Kl9j]N4k>m}WT=!LEjj}:Ei6=-c^hdFEi\?>!97v6+pPR-W\?qB8iXZDOE!M0!kWFS383Wg$YV&y7[%m^r]0000rkM8h@wyfg87VT"
    "MEIcdTS2s%vA3bDPw00A1K1R:*5EFe-uklhw]:v32\?-59t{6JY^GEJ!.WE)c9$008!H1R:=Y@QM2^E*b)q}%jNE9SMuA@ExXC3h/PE{X{$3.HAAxgW>r[D)!Xy8uozX9%}{3GfPmWvET)c1][dH2."
    "iJZpV8vC%loT+%nSc0%nSb}aofa!ZYlR0@"
    "@";
static const struct { const char *line; u32 crc; } film_recipes[] = {
    {"Caduceus Test 0: ]voGqMn=I!00"
    "0", 0x658def83u},
    {"Caduceus Test 1: ZQ*(!02FZWD+l]ajdC{6leG]hZ{4<OS0VwKm35({aGm%XwM9!whb^H=[t33"
    ":", 0x3388713bu},
    {"Caduceus Test 2: }9\?\?}m&M/6+J(]EFlPunb21IER44eLL+*lfi&YeKgc[@xrA8%^q1jfX\?Uoej4lMUTWeYfp0"
    "0", 0xd99a492u},
    {"Caduceus Test 3: 9Ow5bCyy{>C[NUjYsU*-\?nTtDaHm-tJz\?s7R6eDdyn<\?0RbQDqq!5=)d&8mz{+R%"
    "J", 0x76ecau},
    {"Caduceus Test 4: ^B(0:cF9S=D+m-xp-v45\?qo!RqEYf}TX$YEb$ZI7SvqBVrw^/RrwNRwhDX&hgYRj"
    "E", 0xdae18beu},
    {"Caduceus Test 5: guC-Zm/!$1>SuzeYtV}{\?sp)}0*W(6dnS@jRP\?-2dYD44FIQqaq:<=gf6-GOju{iW%n4lLF"
    "b", 0x3a4c8800u},
    {"Caduceus Test 6: zT>h-BBr1<D:Vd2Yr/lc\?stWK&i#4F.aD9&QcsEfS&nMPt#:r[rw^im=H$w%{+R$:Z"
    "Y", 0xf194f25eu},
    {"Caduceus Test 7: 9sxgv2EWZXEy}UNY1GYxem7UPn$@dJ(ktRUdn0Hpdm>6.ryZa<rAi2\?{e{hDgYN"
    "H", 0x84103a19u},
    {"Caduceus Test 8: UemU[sbg/CO1(E+Xi2#W-P}qUzNQ\?]f\?Lo5SI@unSWQI-<X]kXrDy2})(1q8{=wE0ju*c$%kXXq{"
    "Y", 0xc91b8f7cu},
    {"Caduceus Test 9: 7Lobs:j%:uuP{M+<g8gyhqX%!5vSpGdm#681VU=$yn</vt#+Dnq:<Xy)/SSr0"
    "0", 0xc01efac0u},
    {"Caduceus Test 10: e&{FZr%*z[tF4IVK\?nrC.qtOD]Fv^Yc}Wy41=J^^S&nP(No1xghfz]vU[*D#{+R$+0"
    "0", 0xb145a78du},
    {"Caduceus Test 11: *3=y}UY>p)D+l]5^(Um=OX=>}61sOIeLn{9R722mShSyvnMw=4hapI4)ZulO{=wD{jvVY)%nEJT6"
    "A", 0x11f03493u},
    {"Caduceus Test 12: iA@$iCiutU(YYksT^.LkO.=+4aFLXZwEaJ%f\?LB}Sy\?=0rA7(0h!t[Q7fGC*gYQe"
    "a", 0x42158624u},
    {"Caduceus Test 13: /^:i/xlFGyC!rNVY1p28d6xqvd2HVZRL}vnS\?&ry5MIp\?m]-O\?=JBkO0"
    "0", 0x8b468620u},
    {"Caduceus Test 14: O:BdTCv%A&*Q<lfYs!RU*!ItH4.Z)pqC*zHRZUxlShSyAmkD-2q=M)#=O![Z{=wD+ju{j7%m\?9LU"
    "M", 0x93ec1373u},
    {"Caduceus Test 15: 8WJ[\?MV<3-D+82zYvH0f:>[SV3CF>@018K7R723j(zWt*8b>-VCu3I1]7Dhx{+R$+a"
    "o", 0xdacf6884u},
    {"Caduceus Test 16: 3To[(h}JnKDScc4I$sS#\?qmde4.1=jnw={mR71/eShSxGrw^&mrAg>l=Bc<i{+R$vP"
    "A", 0x8afa495bu},
    {"Caduceus Test 17: +o1bexp1FXd7+XP2S]-Ru.eIMH$wx1c#a4S<TJ$pShRmFsYwyzwMqe%)<!wtjuQ0>%mQ%"
    "y", 0xf7363142u},
    {"Caduceus Test 18: !&ypIY)amhD+8B8jg^S%9O{(h0jL&]Sy*asm2jD*aGm{AP&C8GrDRqh)\?P3Z{+R${Z"
    "Y", 0x87b9da2du},
    {"Caduceus Test 19: i/{*&Cxd[ND/H3@Zb-)m)DNLF!Fk@$d5Izc6!cd$ShSy4I8wvms5\?4/f.OS9{+R$+0"
    "0", 0x982b98a4u},
    {"Caduceus Test 20: k#Lmqm@:rdD!Uj:-XVj<4C]enfJU11Sy*6MR72j:S&nPp1YXM4rAra2[B/#v{=wDVjvMT4%ltaBh"
    "#", 0x8e2720c7u},
    {"Caduceus Test 21: ]}F{tCEq:CjeG8w]*uCB\?qU*5=A\?L#d5A8>S41-y>Qv@&q8.J!rAra2)4:R[0"
    "0", 0xaf8c6688u},
    {"Caduceus Test 22: {13P@B:!Aq+B#MsXX1Ft:)J)zH&.1L1DVQdRaBo<dK^}^1YWu\?r8=)^(LrQV{+R$:u"
    "&", 0x87f372f7u},
    {"Caduceus Test 23: R4*y.C)wPkd>xR$jg\?47\?x1vaSg>1:n(y[ZWqI:ESvzsRrAg@1rZ*0k!(Z/7i@/BDkd4l/>70)"
    "L", 0x219c9f5fu},
};
