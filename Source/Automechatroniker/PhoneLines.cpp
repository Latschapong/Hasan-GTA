// Grand Theft Automechatroniker

#include "PhoneLines.h"

namespace
{
	struct FContactInfo
	{
		const TCHAR* Name;
		FLinearColor Color;
	};

	const FContactInfo PhoneContacts[PhoneLines::NumContacts] =
	{
		{ TEXT("Mama"), FLinearColor(0.72f, 0.09f, 0.2f) },
		{ TEXT("Papa"), FLinearColor(0.05f, 0.16f, 0.36f) },
		{ TEXT("Kevin"), FLinearColor(0.75f, 0.3f, 0.01f) },
		{ TEXT("Liam"), FLinearColor(0.07f, 0.3f, 0.12f) },
		{ TEXT("Bünzli (boss)"), FLinearColor(0.24f, 0.24f, 0.26f) },
		{ TEXT("Cousin Edi"), FLinearColor(0.27f, 0.07f, 0.42f) },
		{ TEXT("Taxi Limmat"), FLinearColor(0.6f, 0.36f, 0.01f) },
	};

	const FPhoneLine PhoneMessages[] =
	{
		// ---- Mama ----
		{ EContact::Mama, EDeed::Nothing, TEXT("Hasan, zemi, it's Mama. Why you don't answer? I call three times. I thought you are dead. Anyway, the washing machine makes again this noise."), 161 },
		{ EContact::Mama, EDeed::Nothing, TEXT("Your phone says you are online. A good boy is not online at this hour. A good boy sleeps, or he calls his mother."), 48 },
		{ EContact::Mama, EDeed::Nothing, TEXT("I made too much pita. It is in the freezer, under the peas. The peas are not for eating, they are for Papa's knee."), 73 },
		{ EContact::Mama, EDeed::Nothing, TEXT("The son of the neighbour is now a dentist. I say nothing. I only say it."), 19 },
		{ EContact::Mama, EDeed::Nothing, TEXT("Do you eat vegetables? Ajvar counts."), 11 },
		{ EContact::Mama, EDeed::Nothing, TEXT("Luka said a word in the kindergarten today. The teacher had to ask him how one writes it. Where does he have this word from, Hasan?"), 94 },
		{ EContact::Mama, EDeed::Fight, TEXT("Aunt Shpresa saw you fighting on the street. In the T-shirt that I ironed! Did you at least win?"), 37 },
		{ EContact::Mama, EDeed::Gun, TEXT("Somebody says you walk around with a pistol. I said this is a drill, my son is a mechanic. It is a drill, Hasan. Tell me it is a drill."), 52 },
		{ EContact::Mama, EDeed::Shot, TEXT("They say on the radio somebody is shooting. Stay inside and close the window. If it is you, stay inside also."), 41 },
		{ EContact::Mama, EDeed::Theft, TEXT("Papa's friend says you have a new car. With what money, Hasan? With WHAT money? And is there place for a wardrobe in it?"), 66 },
		{ EContact::Mama, EDeed::RunOver, TEXT("Somebody in the news drives like Uncle Ramadan. You know what happened to the goat of Uncle Ramadan."), 58 },
		{ EContact::Mama, EDeed::Blast, TEXT("An explosion! In Switzerland! My first thought was: does Hasan wear a warm jacket. My second thought I don't say."), 45 },
		{ EContact::Mama, EDeed::Kill, TEXT("Hasan. There is a man on 20 Sekunden News, and he walks like you. Tell me he only walks like you."), 27 },
		{ EContact::Mama, EDeed::Kill, TEXT("The man in the news has your jacket. I bought this jacket. I know this jacket. It was reduced to forty francs."), 39 },
		{ EContact::Mama, EDeed::OfficerHurt, TEXT("You hit a policeman? They have also a mother! I will find her number and say sorry. We will probably become friends."), 88 },
		{ EContact::Mama, EDeed::OfficerKilled, TEXT("I turned off the television. I turned it on again. I turned it off. Call me."), 14 },
		{ EContact::Mama, EDeed::Arrest, TEXT("The police has a nice photo of you. The first time you stand straight. Did they give you something to eat?"), 33 },
		{ EContact::Mama, EDeed::Knockout, TEXT("The hospital called. I said I have no son with this name. Then I cried. Then I baked. Come and get it."), 71 },
		{ EContact::Mama, EDeed::Yard, TEXT("The police has your car? Good. Now you walk. Walking is healthy. Ajde, bring milk."), 16 },
		{ EContact::Mama, EDeed::Fine, TEXT("There is a letter from the police here. I opened it with steam. You drive too fast and you look too thin in the picture."), 55 },
		{ EContact::Mama, EDeed::Drunk, TEXT("Somebody saw our car dance. Cars do not dance, zemi. Give the key to a sober person. Not to Kevin.") },
		{ EContact::Mama, EDeed::Escape, TEXT("Eleven police cars, says the television. For ONE boy. When you were in school, not one teacher ran after you like this."), 62 },
		{ EContact::Mama, EDeed::Stream, TEXT("Luka shows me you on the tablet. You run. Why do you run without a scarf?"), 21 },

		// ---- Papa: only for money, and to brag ----
		{ EContact::Papa, EDeed::Nothing, TEXT("My company has now 14 lorries. You still have one car. Call your mother.") },
		{ EContact::Papa, EDeed::Nothing, TEXT("A colleague needs winter tyres. I said my son does it for free. He comes Saturday at 6.") },
		{ EContact::Papa, EDeed::Theft, TEXT("In my time we also had cars like this. From far away.") },
		{ EContact::Papa, EDeed::Kill, TEXT("Your mother says you are in the news. Do they pay for that?") },
		{ EContact::Papa, EDeed::Blast, TEXT("Did you do that? Wrong place. I have an old garage in Winterthur, it is insured since Monday.") },
		{ EContact::Papa, EDeed::Fine, TEXT("Somebody with my surname owes money to the canton. It is not me. I have asked.") },
		{ EContact::Papa, EDeed::Yard, TEXT("CHF 380 for parking?! In Winterthur you get a room with breakfast for that.") },
		{ EContact::Papa, EDeed::Arrest, TEXT("I told the whole company my son is an expert for cars. Then they showed the video.") },
		{ EContact::Papa, EDeed::Drunk, TEXT("Beer, okay. Car, okay. Together: my slipper.") },
		{ EContact::Papa, EDeed::Escape, TEXT("Not bad. You have that from me.") },

		// ---- Kevin ----
		{ EContact::Kevin, EDeed::Nothing, TEXT("Brüetsch look what I just saw!!! A BADGER. In the middle of Schlieren!"), 0, EKevinPhoto::Thumb },
		{ EContact::Kevin, EDeed::Nothing, TEXT("Rule number 4, Brüetsch: every wall is a door if you believe in it. PS: which hospital takes people without a card?") },
		{ EContact::Kevin, EDeed::Nothing, TEXT("New profile picture. Honest opinion. But only good ones."), 0, EKevinPhoto::Selfie },
		{ EContact::Kevin, EDeed::Nothing, TEXT("Can you legally marry a car. It's for a friend. The friend is a car."), 0 },
		{ EContact::Kevin, EDeed::Nothing, TEXT("There's a goat on the roof of the car wash and nobody asks questions"), 0, EKevinPhoto::Goat },
		{ EContact::Kevin, EDeed::Fight, TEXT("Saw the clip. The left was good. The right was more of a wave.") },
		{ EContact::Kevin, EDeed::Theft, TEXT("NEW CAR! Do we do the thing with the shopping trolley again?? You drive this time, I still have the metal in my knee") },
		{ EContact::Kevin, EDeed::Shot, TEXT("Was that you?? I was in the middle of my meditation video. I leave it in.") },
		{ EContact::Kevin, EDeed::Blast, TEXT("BRÜETSCH. I was three streets away and felt that in my teeth. Respect."), 0, EKevinPhoto::Fire },
		{ EContact::Kevin, EDeed::RunOver, TEXT("He flew over the bus stop!! OVER it!! In slow motion with music it's nearly beautiful") },
		{ EContact::Kevin, EDeed::Kill, TEXT("Are you okay? Not him, you. I've seen the clip. HE is not okay.") },
		{ EContact::Kevin, EDeed::OfficerHurt, TEXT("You hit a COP?? I only ever threw a yoghurt at one and I still dream about it") },
		{ EContact::Kevin, EDeed::OfficerKilled, TEXT("Okay Brüetsch. Okay. Okay okay okay. I'll bring beer and a shovel. Or only beer.") },
		{ EContact::Kevin, EDeed::Arrest, TEXT("Tell them NOTHING!! I once told them everything and it took nine hours. They had to change the pen.") },
		{ EContact::Kevin, EDeed::Knockout, TEXT("You looked so peaceful. I put a blanket on you and drew something on your face") },
		{ EContact::Kevin, EDeed::Drunk, TEXT("You DRINK without me?? And DRIVE without me?? One of the two I would have forgiven") },
		{ EContact::Kevin, EDeed::Escape, TEXT("GOAT!!! Sorry. Not the one on the roof. You. YOU are the goat") },
		{ EContact::Kevin, EDeed::Stream, TEXT("YOU'RE LIVE!!! Wave!! No, not with that!!") },

		// ---- Liam: on the phone he only talks about food ----
		{ EContact::Liam, EDeed::Nothing, TEXT("Do we still have cervelats? This is not a code. I'm hungry.") },
		{ EContact::Liam, EDeed::Nothing, TEXT("There has been a white van in front of my house since Tuesday. It says bakery. NOBODY bakes on a Tuesday.") },
		{ EContact::Liam, EDeed::Shot, TEXT("Somebody ordered a very loud pizza. Please don't order any more.") },
		{ EContact::Liam, EDeed::Theft, TEXT("Nice bread you found there. The baker will look for it. Put it in another bag.") },
		{ EContact::Liam, EDeed::Blast, TEXT("I think somebody left the raclette on.") },
		{ EContact::Liam, EDeed::Kill, TEXT("We do NOT talk about this here. Let's just say: the lasagne is too hot. Let it cool down.") },
		{ EContact::Liam, EDeed::OfficerKilled, TEXT("The lasagne is burning. The kitchen is burning. I'm moving to Portugal. PORTUGAL IS A SIDE DISH.") },
		{ EContact::Liam, EDeed::Arrest, TEXT("Did you tell them the recipe? Blink twice. Damn. Write twice.") },
		{ EContact::Liam, EDeed::Escape, TEXT("There was a helicopter over my couch. I ate eleven messages. Paper ones.") },
		{ EContact::Liam, EDeed::Stream, TEXT("You are on the internet. The INTERNET, Hasan. Get off the internet.") },

		// ---- Bünzli ----
		{ EContact::Buenzli, EDeed::Nothing, TEXT("Good morning Hasan. It is 07:02. Work begins at 07:00. I am not angry. I have only written it down.") },
		{ EContact::Buenzli, EDeed::Nothing, TEXT("Dear Hasan, somebody has put a PET bottle into the paper. I have the fingerprints. Kind regards, W. Bünzli") },
		{ EContact::Buenzli, EDeed::Theft, TEXT("In hall 2 stands a car without papers. I have a form for that. I have a form for everything.") },
		{ EContact::Buenzli, EDeed::Blast, TEXT("The shock wave has moved my tool wall. The 13 now hangs where the 14 belongs. I had to sit down.") },
		{ EContact::Buenzli, EDeed::Kill, TEXT("I saw you in the news. In the WORK TROUSERS. They belong to the company. Please wash at 60 degrees.") },
		{ EContact::Buenzli, EDeed::Fine, TEXT("A speeding letter for the company again. In 41 years I was flashed once. By a photographer. At my wedding.") },
		{ EContact::Buenzli, EDeed::Arrest, TEXT("I had to tell the customer that my apprentice is in prison and her exhaust is therefore not ready. She was very understanding. I was not.") },
		{ EContact::Buenzli, EDeed::Yard, TEXT("Your car stands at the police. At least there it is parked properly.") },
		{ EContact::Buenzli, EDeed::Knockout, TEXT("If you are unconscious, please tell me before 07:00. So I can plan.") },

		// ---- Edi ----
		{ EContact::Edi, EDeed::Nothing, TEXT("Cousin. If somebody asks: the car wash was closed yesterday. If nobody asks: tell them anyway.") },
		{ EContact::Edi, EDeed::Theft, TEXT("Cousin. That is a nice car you found. I know a man who has lost exactly this feeling. 30 percent for me.") },
		{ EContact::Edi, EDeed::Fine, TEXT("A speed camera is only a camera as long as it stands. Think about that, Cousin.") },
		{ EContact::Edi, EDeed::Yard, TEXT("The police yard has a guard only during the day. I say that purely as a friend of the night.") },
		{ EContact::Edi, EDeed::Escape, TEXT("Six stars on the radio. SIX. I raise your prices.") },
		{ EContact::Edi, EDeed::Kill, TEXT("Cousin. I only do cars. For the other thing you need my other cousin.") },
		{ EContact::Edi, EDeed::Stream, TEXT("People film you. Hold the car wash into the camera, I give 10 percent.") },
	};

	const FPhoneReply PhoneReplies[] =
	{
		{ EContact::Mama, TEXT("All good, Mama. Love you."), nullptr },
		{ EContact::Mama, TEXT("That wasn't me, Mama."), nullptr },
		{ EContact::Papa, TEXT("Can you lend me something?"), TEXT("The connection is very bad here.") },
		{ EContact::Papa, TEXT("Yes, Papa."), TEXT("Good talk.") },
		{ EContact::Kevin, TEXT("What is WRONG with you?"), TEXT("A lot Brüetsch. But I have good shoes on") },
		{ EContact::Kevin, TEXT("Respect."), TEXT("I've printed this message") },
		{ EContact::Liam, TEXT("I like lasagne."), TEXT("Not on the phone!!!") },
		{ EContact::Liam, TEXT("Are you okay?"), TEXT("Who gave you this number. Ah, right. Me.") },
		{ EContact::Buenzli, TEXT("Sorry, Herr Bünzli."), TEXT("Noted. 14 minutes will be taken from your break.") },
		{ EContact::Buenzli, TEXT("I'm on my way."), TEXT("On the way is not here.") },
		{ EContact::Edi, TEXT("20 percent."), TEXT("You break my heart. 29.") },
		{ EContact::Edi, TEXT("Who is this?"), TEXT("Very good, Cousin. Exactly like this.") },
	};

	const TCHAR* const PhoneMamaWaits[] =
	{
		TEXT("Hasan?"),
		TEXT("You have read it. I see the two little hooks."),
		TEXT("Fine. I am only your mother. Eighteen hours, Hasan. EIGHTEEN. Without a break."),
		TEXT("Ok."),
		TEXT("I have turned your photo around. It looks at the wall now."),
		TEXT("Mama has added Aunt Shpresa, Uncle Ramadan and 41 others"),
		TEXT("Aunt Shpresa: Is this the boy who does not call his mother?"),
		TEXT("Uncle Ramadan: In my time we had no phone and we called every day."),
		TEXT("Aunt Shpresa: I send this also to the cousins in Sweden."),
	};

	const FLiveLine LivePosts[] =
	{
		{ EDeed::Nothing, TEXT("Somebody has put glass into the green waste in %s. I am still shaking.") },
		{ EDeed::Nothing, TEXT("The bus was one minute EARLY today. I missed it. Who do I sue?") },
		{ EDeed::Nothing, TEXT("Kebab in %s now costs 14 francs. I took a picture and ate that.") },
		{ EDeed::Nothing, TEXT("My neighbour mowed the lawn at 12:04. At noon. In Switzerland. The police is on its way.") },
		{ EDeed::Fight, TEXT("I only wanted to fetch my parcel, and suddenly there was boxing in %s. Free boxing!") },
		{ EDeed::Fight, TEXT("I would have helped, but I had an ice cream in my hand.") },
		{ EDeed::Fight, TEXT("Two grown men in %s. One of them was still on the phone with his wife. She heard everything.") },
		{ EDeed::Gun, TEXT("Man with a gun in %s. I filmed instead of running away. You're welcome.") },
		{ EDeed::Gun, TEXT("He pointed a gun at somebody and still said grüezi first. That's culture.") },
		{ EDeed::Shot, TEXT("These were NOT fireworks. The first of August is in August.") },
		{ EDeed::Shot, TEXT("Somebody shoots in %s. During the QUIET HOURS.") },
		{ EDeed::Shot, TEXT("Stood behind a tree the whole time. It was a very thin tree.") },
		{ EDeed::Theft, TEXT("A car was stolen right in front of me. He indicated when he drove off. Honestly, better than the owner.") },
		{ EDeed::Theft, TEXT("He didn't even adjust the mirrors. Monster.") },
		{ EDeed::Theft, TEXT("Car gone, parking space free. In %s! I don't know who to thank.") },
		{ EDeed::RunOver, TEXT("The pedestrian had right of way. Now he has it from a flower bed.") },
		{ EDeed::RunOver, TEXT("Saw it from the bus stop in %s. The bus was on time, that shocked me the most.") },
		{ EDeed::Blast, TEXT("My window is open now. For ever. Greetings from %s.") },
		{ EDeed::Blast, TEXT("Something exploded in %s and there is gravel in my smoothie.") },
		{ EDeed::Blast, TEXT("I had just washed the car.") },
		{ EDeed::Kill, TEXT("I saw everything. I need a tea. Or a lawyer. Or both.") },
		{ EDeed::Kill, TEXT("There is somebody lying in %s, and the street sweeper only comes on Thursday.") },
		{ EDeed::Kill, TEXT("My shoes were new.") },
		{ EDeed::OfficerHurt, TEXT("The police in %s needs the police.") },
		{ EDeed::OfficerHurt, TEXT("He hit an officer! The officer said ouch in dialect.") },
		{ EDeed::OfficerKilled, TEXT("I'm moving to Aargau. That's how bad it is.") },
		{ EDeed::OfficerKilled, TEXT("They closed the whole street in %s. I only came for bread.") },
		{ EDeed::Arrest, TEXT("They got him! He asked if he can pay in instalments.") },
		{ EDeed::Arrest, TEXT("The police man said please when he put the handcuffs on. I cried a little.") },
		{ EDeed::Knockout, TEXT("He lies there. Does he sleep? Somebody from the canton should have a look at that.") },
		{ EDeed::Escape, TEXT("All police cars of the canton and one boy in a hoodie. My parking fine was solved faster.") },
		{ EDeed::Drunk, TEXT("A red car writes its name on the road in %s. With both lanes.") },
		{ EDeed::Drunk, TEXT("I waved at a car. It waved back. With the whole car.") },
		{ EDeed::Escape, TEXT("He is gone. We all stood here and nobody has seen anything. I have 400 pictures.") },
	};

	const FLiveLine LiveComments[] =
	{
		{ EDeed::Nothing, TEXT("first") },
		{ EDeed::Nothing, TEXT("the hoodie is nice though") },
		{ EDeed::Nothing, TEXT("where was the municipality??") },
		{ EDeed::Nothing, TEXT("in Winterthur that would never happen (it happened yesterday)") },
		{ EDeed::Nothing, TEXT("can we talk about the parking situation instead") },
		{ EDeed::Nothing, TEXT("I know his mother. poor woman") },
		{ EDeed::Nothing, TEXT("that's the apprentice of Bünzli! he changed my tyres. good tyres") },
		{ EDeed::Nothing, TEXT("fake, you can see the wires") },
		{ EDeed::Nothing, TEXT("my kid learned a new word from this video") },
		{ EDeed::Nothing, TEXT("who films like this. are you on a horse") },
		{ EDeed::Nothing, TEXT("I've already written a letter to the editor") },
		{ EDeed::Nothing, TEXT("is this the new advert for the garage") },
		{ EDeed::Nothing, TEXT("and for this we pay taxes") },
		{ EDeed::Nothing, TEXT("back in the days people said grüezi") },
		{ EDeed::Nothing, TEXT("is the bus still running?") },
		{ EDeed::Nothing, TEXT("he is a bit cute") },
		{ EDeed::Fight, TEXT("the left was good") },
		{ EDeed::Fight, TEXT("my aunt hits harder") },
		{ EDeed::Gun, TEXT("he has to store that separately from the ammunition!!") },
		{ EDeed::Gun, TEXT("I only have one of those from the army") },
		{ EDeed::Shot, TEXT("wrong stance. I was in the shooting club 30 years") },
		{ EDeed::Shot, TEXT("who picks up the brass now") },
		{ EDeed::Theft, TEXT("that is MY car") },
		{ EDeed::Theft, TEXT("at last somebody who can parallel park") },
		{ EDeed::RunOver, TEXT("please use the crossing next time") },
		{ EDeed::RunOver, TEXT("8 out of 10, bent knees") },
		{ EDeed::Blast, TEXT("and I'm not allowed to grill on the balcony") },
		{ EDeed::Blast, TEXT("felt it in Dietikon. my budgie speaks now") },
		{ EDeed::Kill, TEXT("does this count as a workplace accident") },
		{ EDeed::Kill, TEXT("someone should tell his landlord. how many rooms??") },
		{ EDeed::OfficerHurt, TEXT("that will be a form") },
		{ EDeed::OfficerHurt, TEXT("respect the uniform. and the moustache") },
		{ EDeed::OfficerKilled, TEXT("ok now it's not funny any more") },
		{ EDeed::Arrest, TEXT("finally. I had popcorn") },
		{ EDeed::Arrest, TEXT("he will be out before my package arrives") },
		{ EDeed::Knockout, TEXT("put him into the recovery position! no, the OTHER way") },
		{ EDeed::Drunk, TEXT("he only wants to use the whole street, he pays taxes for it") },
		{ EDeed::Drunk, TEXT("take the tram, idiot. it is also late but it is straight") },
		{ EDeed::Escape, TEXT("give this boy a job at the railway, he is on time") },
	};

	const TCHAR* const LiveStreamChat[] =
	{
		TEXT("he is behind the container!!"),
		TEXT("left. LEFT!"),
		TEXT("hello from Chur"),
		TEXT("grey hoodie, I just told the 117"),
		TEXT("my mum watches too"),
		TEXT("who is winning"),
		TEXT("don't film, help!! ok film a bit more"),
		TEXT("he looks tired. somebody give him a schorle"),
		TEXT("RUN"),
		TEXT("hold the phone sideways!!!"),
		TEXT("I sit in the police car and watch this lol"),
		TEXT("is that my bike"),
		TEXT("I can see him from my balcony, wave!"),
		TEXT("closer please"),
		TEXT("the stream is better than television"),
		TEXT("I sent the place to the police, sorry not sorry"),
		TEXT("he was in my class. always late"),
		TEXT("can he do a flip"),
	};

	const TCHAR* const LiveUsers[] =
	{
		TEXT("frau_huf"), TEXT("velo.beat"), TEXT("ruedi_1949"), TEXT("nadine.atmet"), TEXT("limmat_leo"),
		TEXT("badi.sandra"), TEXT("linie31fan"), TEXT("vreni_und_waldi"), TEXT("joel.praktikum"), TEXT("heidi.offline"),
		TEXT("grill_urs"), TEXT("schrebergarten7"), TEXT("mel_filmt_alles"), TEXT("parkplatz.peter"), TEXT("sihl_susi"),
	};
}

const TCHAR* PhoneLines::GetName(EContact Who)
{
	return PhoneContacts[static_cast<int32>(Who)].Name;
}

FLinearColor PhoneLines::GetColor(EContact Who)
{
	return PhoneContacts[static_cast<int32>(Who)].Color;
}

TArrayView<const FPhoneLine> PhoneLines::GetMessages()
{
	return MakeArrayView(PhoneMessages);
}

TArrayView<const FPhoneReply> PhoneLines::GetReplies()
{
	return MakeArrayView(PhoneReplies);
}

TArrayView<const TCHAR* const> PhoneLines::GetMamaWaits()
{
	return MakeArrayView(PhoneMamaWaits);
}

const TCHAR* PhoneLines::GetMamaRelief()
{
	return TEXT("He lives! Ajde, eat something. And put on a jacket.");
}

const TCHAR* PhoneLines::GetMamaBigRelief()
{
	return TEXT("He lives! Everybody out of the chat, ajde, he lives! Shpresa, tell also Sweden.");
}

TArrayView<const FLiveLine> PhoneLines::GetPosts()
{
	return MakeArrayView(LivePosts);
}

TArrayView<const FLiveLine> PhoneLines::GetComments()
{
	return MakeArrayView(LiveComments);
}

TArrayView<const TCHAR* const> PhoneLines::GetStreamChat()
{
	return MakeArrayView(LiveStreamChat);
}

TArrayView<const TCHAR* const> PhoneLines::GetUsers()
{
	return MakeArrayView(LiveUsers);
}
