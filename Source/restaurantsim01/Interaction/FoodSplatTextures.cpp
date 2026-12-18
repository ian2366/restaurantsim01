#include "Interaction/FoodSplatTextures.h"

#include "Engine/Texture2D.h"
#include "ImageCore.h"
#include "Math/RandomStream.h"
#include "TextureResource.h"

// 畫法：每個形狀用「到邊緣的距離」（SDF，裡面是負的）表示，邊緣做 1 像素的柔化。
// 座標：圖中間是 (0,0)，往右 +X、往上 +Y，邊緣是 ±1。
// 液體（蛋、醬、咖啡）邊緣顏色深一點，左上內側有一道亮光，看起來濕濕亮亮的。

namespace
{
	using FV2 = FVector2f;

	float SMin(float A, float B, float K)
	{
		// 平滑的聯集：兩坨液體連在一起的地方圓圓地接起來，不會有尖角
		const float H = FMath::Clamp(0.5f + 0.5f * (B - A) / K, 0.f, 1.f);
		return FMath::Lerp(B, A, H) - K * H * (1.f - H);
	}

	float Circle(const FV2& P, const FV2& C, float R)
	{
		return (P - C).Size() - R;
	}

	/** 線段，從 A 的半徑 RA 漸變到 B 的半徑 RB（往下流的一道） */
	float Capsule(const FV2& P, const FV2& A, const FV2& B, float RA, float RB)
	{
		const FV2 AB = B - A;
		const float H = FMath::Clamp(FV2::DotProduct(P - A, AB) / FMath::Max(AB.SizeSquared(), 1e-6f), 0.f, 1.f);
		return (P - (A + AB * H)).Size() - FMath::Lerp(RA, RB, H);
	}

	FV2 Rotate(const FV2& V, float Radians)
	{
		const float S = FMath::Sin(Radians), C = FMath::Cos(Radians);
		return FV2(V.X * C - V.Y * S, V.X * S + V.Y * C);
	}

	/** 旋轉過的橢圓（飯粒）：近似距離 */
	float Ellipse(const FV2& P, const FV2& C, float A, float B, float Radians)
	{
		const FV2 Q = Rotate(P - C, -Radians);
		const float K = FV2(Q.X / A, Q.Y / B).Size();
		return (K - 1.f) * FMath::Min(A, B);
	}

	/** 旋轉過的圓角方塊（手掌、蛋殼碎片） */
	float RoundBox(const FV2& P, const FV2& C, const FV2& Half, float Corner, float Radians)
	{
		const FV2 Q0 = Rotate(P - C, -Radians);
		const FV2 Q(FMath::Abs(Q0.X) - Half.X + Corner, FMath::Abs(Q0.Y) - Half.Y + Corner);
		const FV2 Outside(FMath::Max(Q.X, 0.f), FMath::Max(Q.Y, 0.f));
		return Outside.Size() + FMath::Min(FMath::Max(Q.X, Q.Y), 0.f) - Corner;
	}

	/** 不規則的一坨：半徑隨角度起伏，Spikes 是潑出去的尖刺（角度、長度、寬度） */
	struct FBlob
	{
		FV2 C;
		float R = 0.f;
		float Amp[4] = {};
		float Phase[4] = {};
		TArray<FVector3f> Spikes;

		FBlob(const FV2& InC, float InR, FRandomStream& Rand, float Wobble) : C(InC), R(InR)
		{
			for (int32 k = 0; k < 4; ++k)
			{
				Amp[k] = Rand.FRandRange(0.4f, 1.f) * Wobble / (k + 1);
				Phase[k] = Rand.FRandRange(0.f, 2.f * PI);
			}
		}

		float Dist(const FV2& P) const
		{
			const FV2 V = P - C;
			const float Th = FMath::Atan2(V.Y, V.X);
			float Rr = 1.f;
			for (int32 k = 0; k < 4; ++k)
			{
				Rr += Amp[k] * FMath::Sin((k + 2) * Th + Phase[k]);
			}
			Rr *= R;
			for (const FVector3f& S : Spikes)
			{
				const float D = FMath::FindDeltaAngleRadians(Th, S.X);
				Rr += S.Y * FMath::Exp(-FMath::Square(D / S.Z));
			}
			return V.Size() - Rr;
		}
	};

	float Hash(int32 X, int32 Y, int32 Seed)
	{
		uint32 H = uint32(X) * 374761393u + uint32(Y) * 668265263u + uint32(Seed) * 2246822519u;
		H = (H ^ (H >> 13)) * 1274126177u;
		return float((H ^ (H >> 16)) & 0xFFFF) / 65535.f;
	}

	/** 平滑的雜訊（0~1），手印的油墨不均勻用 */
	float Noise(const FV2& P, int32 Seed)
	{
		const int32 X = FMath::FloorToInt(P.X), Y = FMath::FloorToInt(P.Y);
		const float Fx = P.X - X, Fy = P.Y - Y;
		const float Sx = Fx * Fx * (3.f - 2.f * Fx), Sy = Fy * Fy * (3.f - 2.f * Fy);
		return FMath::Lerp(FMath::Lerp(Hash(X, Y, Seed), Hash(X + 1, Y, Seed), Sx), FMath::Lerp(Hash(X, Y + 1, Seed), Hash(X + 1, Y + 1, Seed), Sx), Sy);
	}

	struct FSplatCanvas
	{
		int32 N;
		float Px;
		TArray<FLinearColor> C; // 顏色 + 不透明度（不是預乘）

		FSplatCanvas(int32 InN, const FLinearColor& Background) : N(InN), Px(2.f / InN)
		{
			// 透明的地方也放主色，貼圖內插時邊緣才不會黑一圈
			C.Init(FLinearColor(Background.R, Background.G, Background.B, 0.f), N * N);
		}

		FV2 At(int32 X, int32 Y) const { return FV2((X + 0.5f) * Px - 1.f, 1.f - (Y + 0.5f) * Px); }

		void Blend(int32 I, const FLinearColor& Col, float A)
		{
			if (A <= 0.f)
			{
				return;
			}
			FLinearColor& D = C[I];
			const float OutA = A + D.A * (1.f - A);
			const FLinearColor Rgb = (Col * A + D * (D.A * (1.f - A))) * (1.f / FMath::Max(OutA, 1e-6f));
			D = FLinearColor(Rgb.R, Rgb.G, Rgb.B, OutA);
		}

		/** 把 Sdf 裡面塗上 Shade(P, 距離) 給的顏色和不透明度；只掃 Min~Max（正規化座標）這塊 */
		template <typename TSdf, typename TShade>
		void Fill(const FV2& Min, const FV2& Max, TSdf&& Sdf, TShade&& Shade)
		{
			const int32 X0 = FMath::Clamp(FMath::FloorToInt((Min.X + 1.f) / Px) - 2, 0, N - 1);
			const int32 X1 = FMath::Clamp(FMath::CeilToInt((Max.X + 1.f) / Px) + 2, 0, N - 1);
			const int32 Y0 = FMath::Clamp(FMath::FloorToInt((1.f - Max.Y) / Px) - 2, 0, N - 1);
			const int32 Y1 = FMath::Clamp(FMath::CeilToInt((1.f - Min.Y) / Px) + 2, 0, N - 1);
			for (int32 Y = Y0; Y <= Y1; ++Y)
			{
				for (int32 X = X0; X <= X1; ++X)
				{
					const FV2 P = At(X, Y);
					const float D = Sdf(P);
					const float Cover = FMath::Clamp(0.5f - D / Px, 0.f, 1.f);
					if (Cover <= 0.f)
					{
						continue;
					}
					float A = 1.f;
					const FLinearColor Col = Shade(P, D, A);
					Blend(Y * N + X, Col, A * Cover);
				}
			}
		}

		template <typename TSdf>
		void FillAll(TSdf&& Sdf, const FLinearColor& Col, float Alpha)
		{
			Fill(FV2(-1.f, -1.f), FV2(1.f, 1.f), Sdf, [&](const FV2&, float, float& A) { A = Alpha; return Col; });
		}
	};

	/** 液體：邊緣深一點（RimDark），左上內側一道亮光（Shine） */
	template <typename TSdf>
	void Liquid(FSplatCanvas& Cv, TSdf&& Sdf, const FLinearColor& Base, float Alpha, float RimDark, float RimWidth, float Shine,
		const FV2& Min = FV2(-1.f, -1.f), const FV2& Max = FV2(1.f, 1.f))
	{
		const FV2 Light = FV2(-0.6f, 0.8f) * 0.035f;
		Cv.Fill(Min, Max, Sdf, [&](const FV2& P, float D, float& A)
		{
			A = Alpha;
			FLinearColor Col = Base * FMath::Lerp(RimDark, 1.f, FMath::SmoothStep(0.f, RimWidth, -D));
			Col.A = 1.f;
			const float Toward = Sdf(P + Light);
			const float Hl = FMath::Clamp(Toward / (Cv.Px * 2.5f), 0.f, 1.f) * FMath::Clamp(-D / (Cv.Px * 2.f), 0.f, 1.f);
			if (Hl > 0.f)
			{
				Col = FMath::Lerp(Col, FLinearColor::White, Hl * Shine);
				A = FMath::Lerp(A, 1.f, Hl * Shine);
			}
			return Col;
		});
	}

	void PaintEgg(FSplatCanvas& Cv)
	{
		FRandomStream Rand(11);
		const FBlob White(FV2(0.f, 0.08f), 0.5f, Rand, 0.14f);
		auto WhiteSdf = [&](const FV2& P)
		{
			float D = White.Dist(P);
			D = SMin(D, Capsule(P, FV2(-0.26f, -0.25f), FV2(-0.3f, -0.78f), 0.09f, 0.055f), 0.1f);
			D = SMin(D, Circle(P, FV2(-0.3f, -0.8f), 0.08f), 0.04f);
			D = SMin(D, Capsule(P, FV2(0.28f, -0.3f), FV2(0.31f, -0.58f), 0.07f, 0.045f), 0.08f);
			D = SMin(D, Circle(P, FV2(0.31f, -0.6f), 0.06f), 0.03f);
			return D;
		};
		// 蛋白：透明的液體。中間幾乎看得到底下的臉，邊緣厚一點、有一圈淡淡的輪廓，
		// 左上一道亮光加幾個小反光點，看起來濕濕亮亮的
		{
			const FV2 Light = FV2(-0.6f, 0.8f) * 0.035f;
			FRandomStream GlintRand(29); // 另一組亂數，蛋黃、蛋殼的位置才不會跟著變
			TArray<FVector3f> Glints; // x, y, 半徑
			for (int32 i = 0; i < 7; ++i)
			{
				const float Ang = GlintRand.FRandRange(0.f, 2.f * PI);
				const FV2 C = FV2(FMath::Cos(Ang), FMath::Sin(Ang)) * GlintRand.FRandRange(0.12f, 0.4f) + FV2(0.f, 0.08f);
				Glints.Add(FVector3f(C.X, C.Y, GlintRand.FRandRange(0.012f, 0.028f)));
			}
			Cv.Fill(FV2(-1.f, -1.f), FV2(1.f, 1.f), WhiteSdf, [&](const FV2& P, float D, float& A)
			{
				const float Edge = 1.f - FMath::SmoothStep(0.f, 0.06f, -D); // 1 = 邊緣，0 = 中間
				A = FMath::Lerp(0.14f, 0.6f, Edge);
				FLinearColor Col = FMath::Lerp(FLinearColor(0.95f, 0.96f, 0.92f), FLinearColor(0.58f, 0.6f, 0.55f), Edge * 0.85f); // 邊緣灰一點，白臉上也看得出輪廓
				const float Hl = FMath::Clamp(WhiteSdf(P + Light) / (Cv.Px * 2.5f), 0.f, 1.f) * FMath::Clamp(-D / (Cv.Px * 2.f), 0.f, 1.f);
				float Glint = 0.f;
				for (const FVector3f& G : Glints)
				{
					Glint = FMath::Max(Glint, 1.f - FMath::SmoothStep(G.Z * 0.5f, G.Z, Circle(P, FV2(G.X, G.Y), 0.f)));
				}
				const float Shine = FMath::Max(Hl * 0.9f, Glint * 0.95f);
				Col = FMath::Lerp(Col, FLinearColor::White, Shine);
				A = FMath::Lerp(A, 0.95f, Shine);
				return Col;
			});
		}

		// 蛋黃：破掉一點，往下流一道
		const FBlob Yolk(FV2(0.05f, 0.1f), 0.2f, Rand, 0.05f);
		auto YolkSdf = [&](const FV2& P)
		{
			float D = Yolk.Dist(P);
			D = SMin(D, Capsule(P, FV2(0.09f, -0.02f), FV2(0.13f, -0.42f), 0.07f, 0.04f), 0.08f);
			D = SMin(D, Circle(P, FV2(0.135f, -0.44f), 0.05f), 0.03f);
			return D;
		};
		Liquid(Cv, YolkSdf, FLinearColor(1.f, 0.66f, 0.04f), 1.f, 0.72f, 0.1f, 0.85f, FV2(-0.2f, -0.55f), FV2(0.32f, 0.36f));

		// 幾片蛋殼
		for (int32 i = 0; i < 3; ++i)
		{
			const float A = Rand.FRandRange(0.f, 2.f * PI);
			const FV2 C = FV2(FMath::Cos(A), FMath::Sin(A)) * Rand.FRandRange(0.3f, 0.45f) + FV2(0.f, 0.08f);
			const FV2 Half(Rand.FRandRange(0.025f, 0.04f), Rand.FRandRange(0.018f, 0.03f));
			const float Rot = Rand.FRandRange(0.f, PI);
			Cv.Fill(C - FV2(0.08f, 0.08f), C + FV2(0.08f, 0.08f), [&](const FV2& P) { return RoundBox(P, C, Half, 0.01f, Rot); },
				[&](const FV2& P, float D, float& Alpha)
				{
					Alpha = 1.f;
					return FMath::Lerp(FLinearColor(0.62f, 0.5f, 0.36f), FLinearColor(0.96f, 0.92f, 0.84f), FMath::SmoothStep(0.f, 0.012f, -D));
				});
		}
	}

	void PaintRice(FSplatCanvas& Cv)
	{
		FRandomStream Rand(42);
		// 底下一層黏黏的米湯
		const FBlob Smear(FV2(0.f, 0.f), 0.36f, Rand, 0.12f);
		Cv.FillAll([&](const FV2& P) { return Smear.Dist(P); }, FLinearColor(0.95f, 0.94f, 0.88f), 0.5f);

		auto Grain = [&](const FV2& C)
		{
			const float Rot = Rand.FRandRange(0.f, PI);
			const float A = Rand.FRandRange(0.058f, 0.07f), B = Rand.FRandRange(0.026f, 0.031f);
			Cv.Fill(C - FV2(0.08f, 0.08f), C + FV2(0.08f, 0.08f), [&](const FV2& P) { return Ellipse(P, C, A, B, Rot); },
				[&](const FV2& P, float D, float& Alpha)
				{
					Alpha = 1.f;
					FLinearColor Col = FMath::Lerp(FLinearColor(0.66f, 0.64f, 0.58f), FLinearColor(0.98f, 0.97f, 0.93f), FMath::SmoothStep(0.f, 0.014f, -D));
					// 每顆飯粒上面一點反光
					const float Hl = FMath::Clamp(1.f - (P - (C + FV2(-0.012f, 0.01f))).Size() / 0.016f, 0.f, 1.f);
					return FMath::Lerp(Col, FLinearColor::White, Hl * 0.8f);
				});
		};
		for (int32 i = 0; i < 170; ++i)
		{
			const float A = Rand.FRandRange(0.f, 2.f * PI);
			const float R = FMath::Sqrt(Rand.FRand());
			Grain(FV2(FMath::Cos(A) * R * 0.38f, FMath::Sin(A) * R * 0.32f));
		}
		for (int32 i = 0; i < 22; ++i)
		{
			const float A = Rand.FRandRange(0.f, 2.f * PI);
			const float R = Rand.FRandRange(0.5f, 0.88f);
			Grain(FV2(FMath::Cos(A) * R, FMath::Sin(A) * R * 0.9f));
		}
	}

	void PaintHandprint(FSplatCanvas& Cv)
	{
		// 生肉汁打上去的手印：掌心、四根手指、大拇指；油墨不均勻
		const float Tilt = FMath::DegreesToRadians(-8.f);
		const FV2 Fingers[4][2] = {
			{ FV2(-0.27f, -0.06f), FV2(-0.36f, 0.47f) },
			{ FV2(-0.09f, -0.04f), FV2(-0.12f, 0.66f) },
			{ FV2(0.09f, -0.04f), FV2(0.1f, 0.62f) },
			{ FV2(0.26f, -0.07f), FV2(0.33f, 0.44f) },
		};
		auto HandSdf = [&](const FV2& P)
		{
			float D = RoundBox(P, FV2(0.f, -0.32f), FV2(0.31f, 0.27f), 0.14f, Tilt);
			for (const auto& F : Fingers)
			{
				D = SMin(D, Capsule(P, F[0], F[1], 0.068f, 0.062f), 0.05f);
			}
			D = SMin(D, Capsule(P, FV2(-0.26f, -0.42f), FV2(-0.6f, -0.1f), 0.085f, 0.07f), 0.06f);
			return D;
		};
		Cv.Fill(FV2(-1.f, -1.f), FV2(1.f, 1.f), HandSdf, [&](const FV2& P, float D, float& A)
		{
			const float Ink = FMath::Lerp(0.7f, 1.f, Noise(P * 9.f, 3)) * FMath::Lerp(0.85f, 1.f, Noise(P * 23.f, 4));
			A = 0.92f * Ink;
			return FMath::Lerp(FLinearColor(0.17f, 0.006f, 0.004f), FLinearColor(0.30f, 0.009f, 0.006f), FMath::SmoothStep(0.f, 0.06f, -D));
		});
	}

	void PaintSauce(FSplatCanvas& Cv)
	{
		FRandomStream Rand(23);
		// 上面一大坨（橫的橢圓），底下流出幾道細細的
		FBlob Top(FV2(0.f, 0.52f), 0.36f, Rand, 0.1f);
		// 每道：x、流到哪、粗細
		const FVector3f Drips[5] = {
			FVector3f(-0.36f, 0.02f, 0.045f), FVector3f(-0.15f, -0.7f, 0.055f), FVector3f(0.04f, -0.4f, 0.045f),
			FVector3f(0.2f, -0.9f, 0.055f), FVector3f(0.38f, -0.5f, 0.04f),
		};
		auto SauceSdf = [&](const FV2& P)
		{
			const float B = Top.Dist(FV2(P.X * 0.78f, 0.52f + (P.Y - 0.52f) * 1.05f));
			float D = B;
			for (const FVector3f& Dr : Drips)
			{
				const FV2 End(Dr.X, Dr.Y);
				float Drip = Capsule(P, FV2(Dr.X, 0.35f), End, Dr.Z, Dr.Z * 0.8f);
				Drip = FMath::Min(Drip, Circle(P, End - FV2(0.f, Dr.Z * 0.1f), Dr.Z * 1.2f)); // 底下一顆垂著
				D = FMath::Min(D, SMin(B, Drip, 0.12f)); // 每道各自跟上面那坨接起來，道跟道之間不會黏在一起
			}
			return D;
		};
		Liquid(Cv, SauceSdf, FLinearColor(0.14f, 0.012f, 0.004f), 0.95f, 0.55f, 0.1f, 0.35f);
	}

	void PaintCoffee(FSplatCanvas& Cv)
	{
		FRandomStream Rand(7);
		FBlob Splash(FV2(0.f, 0.05f), 0.36f, Rand, 0.1f);
		for (int32 i = 0; i < 18; ++i)
		{
			Splash.Spikes.Add(FVector3f(Rand.FRandRange(-PI, PI), Rand.FRandRange(0.05f, 0.2f), Rand.FRandRange(0.08f, 0.16f)));
		}
		TArray<FVector3f> Drops; // x, y, r
		for (int32 i = 0; i < 26; ++i)
		{
			const float A = Rand.FRandRange(-PI, PI);
			const float R = Rand.FRandRange(0.55f, 0.92f);
			Drops.Add(FVector3f(FMath::Cos(A) * R, 0.05f + FMath::Sin(A) * R * 0.95f, Rand.FRandRange(0.016f, 0.045f)));
		}
		const FVector3f Drips[3] = { FVector3f(-0.15f, -0.72f, 0.045f), FVector3f(0.05f, -0.93f, 0.05f), FVector3f(0.22f, -0.6f, 0.04f) };
		auto CoffeeSdf = [&](const FV2& P)
		{
			float D = Splash.Dist(P);
			for (const FVector3f& Dr : Drips)
			{
				D = SMin(D, FMath::Min(Capsule(P, FV2(Dr.X, -0.15f), FV2(Dr.X, Dr.Y), Dr.Z, Dr.Z * 0.8f), Circle(P, FV2(Dr.X, Dr.Y), Dr.Z * 1.15f)), 0.08f);
			}
			for (const FVector3f& Dp : Drops)
			{
				D = FMath::Min(D, Circle(P, FV2(Dp.X, Dp.Y), Dp.Z));
			}
			return D;
		};
		// 咖啡漬：深褐色，中間稍淡、邊緣深（乾掉的咖啡圈），濕的地方亮一點
		const FV2 Light = FV2(-0.6f, 0.8f) * 0.035f;
		Cv.Fill(FV2(-1.f, -1.f), FV2(1.f, 1.f), CoffeeSdf, [&](const FV2& P, float D, float& A)
		{
			A = 0.94f;
			FLinearColor Col = FMath::Lerp(FLinearColor(0.015f, 0.006f, 0.002f), FLinearColor(0.04f, 0.017f, 0.006f), FMath::SmoothStep(0.f, 0.22f, -D));
			const float Hl = FMath::Clamp(CoffeeSdf(P + Light) / (Cv.Px * 2.5f), 0.f, 1.f) * FMath::Clamp(-D / (Cv.Px * 2.f), 0.f, 1.f);
			Col = FMath::Lerp(Col, FLinearColor::White, Hl * 0.35f);
			A = FMath::Lerp(A, 1.f, Hl * 0.35f);
			return Col;
		});
	}

	FLinearColor MainColor(EFoodSplatKind Kind)
	{
		switch (Kind)
		{
		case EFoodSplatKind::EggFace: return FLinearColor(0.97f, 0.95f, 0.86f);
		case EFoodSplatKind::RiceCoat: return FLinearColor(0.98f, 0.97f, 0.93f);
		case EFoodSplatKind::Handprint: return FLinearColor(0.26f, 0.008f, 0.005f);
		case EFoodSplatKind::SauceDrip: return FLinearColor(0.14f, 0.012f, 0.004f);
		case EFoodSplatKind::CoffeeSplash: return FLinearColor(0.03f, 0.012f, 0.004f);
		default: return FLinearColor::White;
		}
	}
}

void FFoodSplatTextures::Paint(EFoodSplatKind Kind, int32 InSize, TArray<FColor>& Out)
{
	FSplatCanvas Cv(FMath::Max(InSize, 8), MainColor(Kind));
	switch (Kind)
	{
	case EFoodSplatKind::EggFace: PaintEgg(Cv); break;
	case EFoodSplatKind::RiceCoat: PaintRice(Cv); break;
	case EFoodSplatKind::Handprint: PaintHandprint(Cv); break;
	case EFoodSplatKind::SauceDrip: PaintSauce(Cv); break;
	case EFoodSplatKind::CoffeeSplash: PaintCoffee(Cv); break;
	default: break;
	}
	// 圖的最外圈一定是透明的（貼花才不會印出方框）
	for (int32 i = 0; i < Cv.N; ++i)
	{
		Cv.C[i].A = Cv.C[(Cv.N - 1) * Cv.N + i].A = Cv.C[i * Cv.N].A = Cv.C[i * Cv.N + Cv.N - 1].A = 0.f;
	}
	Out.SetNumUninitialized(Cv.C.Num());
	for (int32 i = 0; i < Cv.C.Num(); ++i)
	{
		Out[i] = Cv.C[i].ToFColor(true);
	}
}

UTexture2D* FFoodSplatTextures::Get(EFoodSplatKind Kind)
{
	// 每種食材只畫一次，之後一直留著（5 張 256×256，共約 1.3 MB）。
	// 不讓 GC 收掉：收掉再重畫的那一刻貼圖還沒上傳到顯示卡，貼花會先印出一個黑框
	static TMap<uint8, UTexture2D*> Cache;
	if (UTexture2D* const* Existing = Cache.Find(uint8(Kind)))
	{
		if (IsValid(*Existing))
		{
			return *Existing;
		}
	}
	TArray<FColor> Pixels;
	Paint(Kind, Size, Pixels);
	// 上傳成線性顏色（材質用 Linear Color 讀）：transient 貼圖的 sRGB 旗標在貼花上沒有作用，用 sRGB 的話深色會變得很淡
	for (FColor& C : Pixels)
	{
		const uint8 A = C.A;
		C = FLinearColor::FromSRGBColor(C).ToFColor(false);
		C.A = A;
	}
	// 只用 FImage 標頭裡的東西（ImageCore 模組沒有在 Build.cs 裡，不能呼叫它要連結的函式）
	FImage Image;
	Image.SizeX = Size;
	Image.SizeY = Size;
	Image.NumSlices = 1;
	Image.Format = ERawImageFormat::BGRA8;
	Image.GammaSpace = EGammaSpace::Linear;
	Image.RawData.SetNumUninitialized(int64(Pixels.Num()) * sizeof(FColor));
	FMemory::Memcpy(Image.RawData.GetData(), Pixels.GetData(), Pixels.Num() * sizeof(FColor));
	UTexture2D* Tex = UTexture2D::CreateTransientFromImage(&Image, *FString::Printf(TEXT("T_FoodSplat_%d"), int32(Kind)));
	if (!Tex)
	{
		return nullptr;
	}
	Tex->SRGB = false;
	Tex->AddressX = TA_Clamp;
	Tex->AddressY = TA_Clamp;
	Tex->Filter = TF_Bilinear;
	Tex->UpdateResource();
	Tex->AddToRoot();
	Cache.Add(uint8(Kind), Tex);
	return Tex;
}

void FFoodSplatTextures::Warm()
{
	for (const EFoodSplatKind Kind : { EFoodSplatKind::EggFace, EFoodSplatKind::RiceCoat, EFoodSplatKind::Handprint, EFoodSplatKind::SauceDrip, EFoodSplatKind::CoffeeSplash })
	{
		Get(Kind);
	}
}
