// Copyright 2014-2026 Antmicro <antmicro.com>
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//
// SPDX-License-Identifier: Apache-2.0

#include <grvl/Manager.h>
#include <grvl/component/Graph.h>
#include <grvl/render/Compositor.h>
#include <grvl/render/RasterizerState.h>

#include <cassert>
#include <cmath>

namespace grvl {

    Graph* Graph::BuildFromXML(XmlElement xml)
    {
        Manager& manager = Manager::GetInstance();

        Graph* graph = new Graph(0, 0, 0, 0);
        graph->InitFromXML(xml);

        const int32_t horizontal = xml.Attribute("horizontalPadding").ElseStyle().Parse<int32_t>().GetOr(0);
        const int32_t vertical = xml.Attribute("verticalPadding").ElseStyle().Parse<int32_t>().GetOr(0);

        graph->SetHorizontalPadding(horizontal);
        graph->SetVerticalPadding(vertical);

        if(auto top = xml.Attribute("topPadding").ElseStyle().Parse<int32_t>()) {
            graph->SetTopPadding(top.Get());
        }

        if(auto bottom = xml.Attribute("bottomPadding").ElseStyle().Parse<int32_t>()) {
            graph->SetBottomPadding(bottom.Get());
        }

        const int32_t verticalOffset = xml.Attribute("textVerticalOffset").ElseStyle().Parse<int32_t>().GetOr(0);
        graph->SetTextVerticalOffset(verticalOffset);

        graph->SetTextColor(xml.Attribute("textColor").ElseStyle().ParseColor().GetOr(COLOR_ARGB8888_WHITE));
        graph->SetStartingGradientColor(xml.Attribute("gradientStartColor").ElseStyle().ParseColor().GetOr(COLOR_ARGB8888_WHITE));
        graph->SetEndingGradientColor(xml.Attribute("gradientEndColor").ElseStyle().ParseColor().GetOr(COLOR_ARGB8888_WHITE));

        std::string fontName = xml.Attribute("font").ElseStyle().GetOr("normal");
        Font* font = manager.GetFontPointer(fontName.c_str());

        if(!font) {
            Log(WARN, "Setting invalid label font %s, the label isn't going to be drawn", fontName.c_str());
        }
        graph->SetTextFont(font);

        return graph;
    }

    void Graph::SetHorizontalPadding(uint32_t horizontalPadding)
    {
        HorizontalPadding = horizontalPadding;
        InvalidateState();
    }

    void Graph::SetVerticalPadding(uint32_t verticalPadding)
    {
        SetTopPadding(verticalPadding);
        SetBottomPadding(verticalPadding);
    }

    void Graph::SetTopPadding(uint32_t topPadding)
    {
        TopPadding = topPadding;
        InvalidateState();
    }

    void Graph::SetBottomPadding(uint32_t bottomPadding)
    {
        BottomPadding = bottomPadding;
        InvalidateState();
    }

    void Graph::SetTextVerticalOffset(uint32_t textVerticalOffset)
    {
        TextVerticalOffset = textVerticalOffset;
        InvalidateState();
    }

    void Graph::SetTextColor(uint32_t textColor)
    {
        TextColor = textColor;
        InvalidateState();
    }

    void Graph::SetTextFont(Font* font)
    {
        TextFont = font;
        InvalidateState();
    }

    void Graph::SetStartingGradientColor(uint32_t startingGradientColor)
    {
        GradientStartColor = startingGradientColor;
        InvalidateState();
    }

    void Graph::SetEndingGradientColor(uint32_t endingGradientColor)
    {
        GradientEndColor = endingGradientColor;
        InvalidateState();
    }

    void Graph::AddData(float value)
    {
        graphMinValue = std::min(graphMinValue, value);
        graphMaxValue = std::max(graphMaxValue, value);
        graphData.emplace_back(value);

        cubicSpline = CubicSplineInterpolation(graphData);

        InvalidateState();
    }

    void Graph::ClearData()
    {
        graphMinValue = std::numeric_limits<float>::max();
        graphMaxValue = std::numeric_limits<float>::lowest();

        graphData.clear();
        cubicSpline = CubicSpline {};

        InvalidateState();
    }

    // From https://en.wikipedia.org/wiki/Spline_(mathematics)#Algorithm_for_computing_natural_cubic_splines
    Graph::CubicSpline Graph::CubicSplineInterpolation(const std::vector<float>& dataValues)
    {
        int n = dataValues.size() - 1;

        if(n < 2) {
            return CubicSpline {};
        }

        CubicSpline cubicSpline {};

        cubicSpline.a.insert(cubicSpline.a.begin(), dataValues.begin(), dataValues.end());
        cubicSpline.b = std::vector<float>(n);
        cubicSpline.d = std::vector<float>(n);
        std::vector<float> h;
        for(int i = 0; i < n; ++i) {
            h.emplace_back(1);
        }

        std::vector<float> alpha;
        alpha.emplace_back(0);
        for(int i = 1; i < n; ++i) {
            alpha.emplace_back(3 * (cubicSpline.a[i + 1] - cubicSpline.a[i]) / h[i] - 3 * (cubicSpline.a[i] - cubicSpline.a[i - 1]) / h[i - 1]);
        }

        cubicSpline.c = std::vector<float>(n + 1);
        auto l = std::vector<float>(n + 1);
        auto mu = std::vector<float>(n + 1);
        auto z = std::vector<float>(n + 1);

        l[0] = 1;
        mu[0] = 0;
        z[0] = 0;

        for(int i = 1; i < n; ++i) {
            l[i] = 2 * (i + 1 - (i - 1)) - h[i - 1] * mu[i - 1];
            mu[i] = h[i] / l[i];
            z[i] = (alpha[i] - h[i - 1] * z[i - 1]) / l[i];
        }

        l[n] = 1;
        z[n] = 0;
        cubicSpline.c[n] = 0;

        for(int j = n - 1; j >= 0; --j) {
            cubicSpline.c[j] = z[j] - mu[j] * cubicSpline.c[j + 1];
            cubicSpline.b[j] = (cubicSpline.a[j + 1] - cubicSpline.a[j]) / h[j] - h[j] * (cubicSpline.c[j + 1] + 2 * cubicSpline.c[j]) / 3;
            cubicSpline.d[j] = (cubicSpline.c[j + 1] - cubicSpline.c[j]) / 3 / h[j];
        }

        return cubicSpline;
    }

    void Graph::Draw(Compositor& compositor, int32_t ParentRenderX, int32_t ParentRenderY)
    {
        if(!Visible) {
            return;
        }

        const int32_t drawX = ParentRenderX + X;
        const int32_t drawY = ParentRenderY + Y;

        if(rastState == nullptr) {
            rastState = compositor.CreateState(drawX, drawY, Width, Height, Format::ARGB8888);
            Redraw(rastState->GetRasterizer(), 0, 0);
        } else {
            rastState->SetPosition(drawX, drawY);
        }

        compositor.Enqueue(*rastState);
    }

    void Graph::Redraw(Painter& painter, int32_t x, int32_t y)
    {
        if(!Visible) {
            return;
        }

        if(Width <= 0 || Height <= 0) {
            return;
        }

        DrawBackgroundItems(painter, x, y, Width, Height);

        int32_t PaddedRenderX = x + HorizontalPadding;
        int32_t PaddedRenderY = y + TopPadding;
        int32_t PaddedRenderWidth = Width - HorizontalPadding * 2;
        int32_t PaddedRenderHeight = Height - TopPadding - BottomPadding;
        DrawLinesConnectingColumnPoints(painter, PaddedRenderX, PaddedRenderY, PaddedRenderWidth, PaddedRenderHeight);
    }

    void Graph::InvalidateState()
    {
        Component::InvalidateState();
        rastState = nullptr;
    }

    void Graph::DrawBackgroundItems(Painter& painter, int32_t RenderX, int32_t RenderY, int32_t RenderWidth, int32_t RenderHeight)
    {
        painter.FillRectangle(RenderX, RenderY, RenderWidth, RenderHeight, BackgroundColor);
        DrawBorderIfNecessary(painter, RenderX, RenderY, RenderWidth, RenderHeight);
    }

    void Graph::DrawLinesConnectingColumnPoints(Painter& painter, int32_t RenderX, int32_t RenderY, int32_t RenderWidth, int32_t RenderHeight)
    {
        if(graphData.size() <= 2) {
            return;
        }

        int interval = RenderWidth / (graphData.size() - 1);

        for(int32_t index = 0; index < static_cast<int32_t>(graphData.size()) - 1; ++index) {
            DrawCubicSpline(painter, RenderX + interval * index, RenderY, RenderX + interval * (index + 1), RenderHeight, cubicSpline.a[index], cubicSpline.b[index], cubicSpline.c[index], cubicSpline.d[index]);

            Point currentPoint = CalculateGraphPointFromData(index, RenderWidth, RenderHeight);
            DrawDataLabel(painter, RenderX, RenderY, RenderWidth, RenderHeight, currentPoint, graphData[index]);
        }

        Point currentPoint = CalculateGraphPointFromData(graphData.size() - 1, RenderWidth, RenderHeight);
        DrawDataLabel(painter, RenderX, RenderY, RenderWidth, RenderHeight, currentPoint, graphData[graphData.size() - 1]);
    }

    Graph::Point Graph::CalculateGraphPointFromData(int graphDataValueIndex, int32_t RenderWidth, int32_t RenderHeight)
    {
        assert(graphDataValueIndex >= 0 && graphDataValueIndex < static_cast<int64_t>(graphData.size()));

        float data = graphData[graphDataValueIndex];

        int32_t XPosition = RenderWidth * graphDataValueIndex / (graphData.size() - 1);

        float normalizedYCoordinate = 1.0f - (data - graphMinValue) / (graphMaxValue - graphMinValue);
        int32_t YPosition = RenderHeight * normalizedYCoordinate;

        return { XPosition, YPosition };
    }

    void Graph::DrawCubicSpline(Painter& painter, int32_t StartX, int32_t StartY, int32_t EndX, int32_t GraphHeight, float a, float b, float c, float d)
    {
        float dx = 1.0f / static_cast<float>(EndX - StartX);

        bool draw = false;
        float prevX = 0;
        float prevY = 0;

        for(int i = 0; i < EndX - StartX; ++i) {
            float x = dx * i;
            float curveValue = a + b * x + c * x * x + d * x * x * x;
            float normalizedCurveValue = 1.0f - (curveValue - graphMinValue) / (graphMaxValue - graphMinValue);
            float PixelX = StartX + i;
            float PixelY = static_cast<float>(StartY) + static_cast<float>(GraphHeight) * normalizedCurveValue;
            DrawGradientUnderTheCurveIfNeeded(painter, PixelX, PixelY, StartY + GraphHeight, normalizedCurveValue);

            if(draw && (static_cast<int>(prevX) != static_cast<int>(PixelX))) {
                painter.DrawLine(prevX, prevY, PixelX, PixelY, ForegroundColor);
            }

            prevX = PixelX;
            prevY = PixelY;
            draw = true;
        }
    }

    float Graph::EvaluateSplineCurve(float x)
    {
        int i = static_cast<int>(std::floor(x));

        double dx = x - i;
        return cubicSpline.a[i] + cubicSpline.b[i] * dx + cubicSpline.c[i] * dx * dx + cubicSpline.d[i] * dx * dx * dx;
    }

    void Graph::DrawGradientUnderTheCurveIfNeeded(Painter& painter, int32_t PixelX, int32_t PixelY, int32_t EndY, float normalizedCurveYPosition)
    {
        if(HasGradientBackground()) {
            painter.DrawGradientVLine(PixelX, PixelY, EndY, GradientStartColor, GradientEndColor, normalizedCurveYPosition);
        }
    }

    void Graph::DrawDataLabel(Painter& painter, int32_t RenderX, int32_t RenderY, int32_t RenderWidth, int32_t RenderHeight, Point dataPoint, float dataValue)
    {
        std::string dataLabel = std::to_string(static_cast<int>(dataValue));
        uint16_t TextSize = TextFont->GetWidth(dataLabel.c_str());
        uint16_t BeginX = dataPoint.x - (TextSize / 2);
        uint16_t BeginY = dataPoint.y + TextFont->GetFontHeight() - TextVerticalOffset;
        painter.DisplayAntialiasedString(
            TextFont,
            RenderX + BeginX,
            RenderY + BeginY,
            dataLabel.c_str(),
            TextColor);
    }

    void Graph::PopulateJavaScriptObject(JSObjectBuilder& jsObjectBuilder)
    {
        Component::PopulateJavaScriptObject(jsObjectBuilder);
        jsObjectBuilder.AttachMemberFunction("AddData", Graph::JSAddDataWrapper, 1);
        jsObjectBuilder.AttachMemberFunction("ClearData", Graph::JSClearDataWrapper, 0);
    }

    duk_ret_t Graph::JSAddDataWrapper(duk_context* ctx)
    {
        duk_push_this(ctx);
        duk_get_prop_string(ctx, -1, JSEngine::C_OBJECT_POINTER_KEY);
        auto graph = static_cast<Graph*>(duk_to_pointer(ctx, -1));
        if(!graph) {
            return 0;
        }

        float data = duk_to_number(ctx, 0);
        graph->AddData(data);

        return 0;
    }

    duk_ret_t Graph::JSClearDataWrapper(duk_context* ctx)
    {
        duk_push_this(ctx);
        duk_get_prop_string(ctx, -1, JSEngine::C_OBJECT_POINTER_KEY);
        auto graph = static_cast<Graph*>(duk_to_pointer(ctx, -1));
        if(!graph) {
            return 0;
        }

        graph->ClearData();

        return 0;
    }

    void Graph::CollectColorProperties(std::vector<ColorProperty>& properties) const
    {
        Component::CollectColorProperties(properties);
        properties.insert(properties.end(),
                          {
                              { "textColor", nullptr, CallSetter<Graph, &Graph::SetTextColor> },
                              { "gradientStartColor", nullptr, CallSetter<Graph, &Graph::SetStartingGradientColor> },
                              { "gradientEndColor", nullptr, CallSetter<Graph, &Graph::SetEndingGradientColor> },
                          });
    }

} /* namespace grvl */
